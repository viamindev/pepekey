#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define COBJMACROS
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <shellapi.h>
#include <mmsystem.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <wchar.h>
extern void initialize(const char *, void (*)(int, const char *));
extern void begin_session(bool, bool), samples(const float *, size_t), end_session(void);
extern float speech_level(void);
#include "panel.h"
#include "input.h"

enum { TRAY = WM_APP + 1, RESULT, WATCH = 2, WAIT_RELEASE, KEY_ID = 10 };
static HWND window;
static NOTIFYICONDATAW tray;
static UINT taskbar;
static BOOL ready, processing, discard, bound;
static DWORD ru, en, toggle, focus, sound, output, shortcut;
static HWAVEIN mic;
static WAVEHDR buffers[8];
static int16_t pcm[8][640];
static ULONGLONG started;
static const UINT keys[] = {VK_SPACE, VK_F8, VK_F9};
static const wchar_t *names[] = {L"Ctrl + Alt + Space", L"F8", L"F9"};
#define UI(r, e) (ru ? L##r : L##e)

static void settings(BOOL save) {
    HKEY key;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\PepeKey", 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &key,
                        NULL))
        return;
    struct {
        const wchar_t *name;
        DWORD *value, max;
    } entries[] = {{L"RussianUI", &ru, 1},     {L"English", &en, 1},  {L"Toggle", &toggle, 1},
                   {L"Focus", &focus, 1},      {L"Sound", &sound, 1}, {L"Output", &output, COPY},
                   {L"Shortcut", &shortcut, 2}};
    for (size_t i = 0; i < ARRAYSIZE(entries); i++) {
        DWORD n = sizeof(DWORD), v;
        if (save)
            RegSetValueExW(key, entries[i].name, 0, REG_DWORD, (BYTE *)entries[i].value, n);
        else if (!RegGetValueW(key, NULL, entries[i].name, RRF_RT_REG_DWORD, NULL, &v, &n) &&
                 v <= entries[i].max)
            *entries[i].value = v;
    }
    RegCloseKey(key);
}
static void status(const wchar_t *s, BOOL notify) {
    tray.uFlags = NIF_TIP;
    swprintf(tray.szTip, ARRAYSIZE(tray.szTip), L"PepeKey · %ls · %ls", s, names[shortcut]);
    if (notify) {
        tray.uFlags |= NIF_INFO;
        tray.dwInfoFlags = NIIF_INFO | NIIF_NOSOUND;
        wcscpy(tray.szInfoTitle, L"PepeKey");
        lstrcpynW(tray.szInfo, s, ARRAYSIZE(tray.szInfo));
    }
    Shell_NotifyIconW(NIM_MODIFY, &tray);
}
static void addTray(void) {
    tray.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    Shell_NotifyIconW(NIM_ADD, &tray);
}
static void idle(BOOL notify) {
    status(!bound ? UI("Сочетание занято", "Shortcut unavailable") : UI("Готово", "Ready"), notify || !bound);
}
static BOOL bindKey(DWORD index) {
    if (bound && index == shortcut)
        return TRUE;
    if (!RegisterHotKey(window, KEY_ID + index, MOD_NOREPEAT | (index ? 0 : MOD_CONTROL | MOD_ALT),
                        keys[index]))
        return FALSE;
    if (bound)
        UnregisterHotKey(window, KEY_ID + shortcut);
    bound = TRUE;
    shortcut = index;
    return TRUE;
}
// Messages only wake the UI. Keep ownership of engine strings inside the process.
typedef struct Reply {
    struct Reply *next;
    int code;
    wchar_t text[];
} Reply;
static SRWLOCK lock = SRWLOCK_INIT;
static Reply *head, *tail, *pendingFinal;
static ULONGLONG finalDeadline;
static void report(int code, const char *s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    Reply *reply = calloc(1, sizeof(Reply) + n * sizeof(wchar_t));
    if (!reply)
        return;
    reply->code = code;
    MultiByteToWideChar(CP_UTF8, 0, s, -1, reply->text, n);
    AcquireSRWLockExclusive(&lock);
    if (tail)
        tail->next = reply;
    else
        head = reply;
    tail = reply;
    ReleaseSRWLockExclusive(&lock);
    PostMessageW(window, RESULT, 0, 0);
}
static Reply *takeReply(void) {
    AcquireSRWLockExclusive(&lock);
    Reply *r = head;
    if (r) {
        head = r->next;
        if (!head)
            tail = NULL;
    }
    ReleaseSRWLockExclusive(&lock);
    return r;
}
static BOOL isBuffer(LPARAM l) {
    for (size_t i = 0; i < ARRAYSIZE(buffers); i++)
        if (l == (LPARAM)&buffers[i])
            return TRUE;
    return FALSE;
}
static void consume(WAVEHDR *b) {
    float chunk[640];
    size_t n = b->dwBytesRecorded / 2;
    for (size_t i = 0; i < n; i++)
        chunk[i] = ((int16_t *)b->lpData)[i] / 32768.f;
    if (n)
        samples(chunk, n);
}
static void closeInput(BOOL flush) {
    if (!mic)
        return;
    waveInReset(mic);
    MSG msg;
    while (PeekMessageW(&msg, window, MM_WIM_DATA, MM_WIM_DATA, PM_REMOVE))
        if (flush && msg.wParam == (WPARAM)mic && isBuffer(msg.lParam))
            consume((WAVEHDR *)msg.lParam);
    for (int i = 0; i < 8; i++)
        if (buffers[i].dwFlags & WHDR_PREPARED)
            waveInUnprepareHeader(mic, &buffers[i], sizeof(WAVEHDR));
    waveInClose(mic);
    mic = NULL;
}
static void stop(BOOL cancel) {
    if (!mic)
        return;
    KillTimer(window, WATCH);
    closeInput(!cancel);
    if (!cancel && output == LIVE) followField();
    discard = cancel;
    processing = TRUE;
    end_session();
    if (sound && !cancel)
        PlaySoundW(L"SystemDefault", NULL, SND_ALIAS | SND_ASYNC | SND_NODEFAULT);
    status(UI("Распознаю…", "Transcribing…"), FALSE);
}
static void start(void) {
    if (!ready || processing || mic)
        return;
    foreground = GetForegroundWindow();
    clearTarget();
    if (output != COPY)
        field = editable();
    WAVEFORMATEX fmt = {WAVE_FORMAT_PCM, 1, 16000, 32000, 2, 16, 0};
    if (waveInOpen(&mic, WAVE_MAPPER, &fmt, (DWORD_PTR)window, 0, CALLBACK_WINDOW) != MMSYSERR_NOERROR) {
        mic = NULL;
        goto failed;
    }
    for (int i = 0; i < 8; i++) {
        WAVEHDR *b = &buffers[i];
        *b = (WAVEHDR){.lpData = (LPSTR)pcm[i], .dwBufferLength = sizeof pcm[i]};
        if (waveInPrepareHeader(mic, b, sizeof *b) || waveInAddBuffer(mic, b, sizeof *b))
            goto failed;
    }
    if (waveInStart(mic))
        goto failed;
    begin_session(en, focus);
    started = GetTickCount64();
    if (!SetTimer(window, WATCH, 25, NULL)) {
        stop(TRUE);
        return;
    }
    showPanel(foreground);
    if (sound)
        PlaySoundW(L"SystemAsterisk", NULL, SND_ALIAS | SND_ASYNC | SND_NODEFAULT);
    status(field ? UI("Идёт запись", "Recording")
                 : UI("Запись · Только копирование", "Recording · Clipboard only"),
           FALSE);
    return;
failed:
    closeInput(FALSE);
    clearTarget();
    status(UI("Проверьте доступ к микрофону", "Check microphone access"), TRUE);
}
static void result(int code, wchar_t *s) {
    if (code < 0) {
        stop(TRUE);
        ready = FALSE;
        processing = FALSE;
        clearTarget();
        status(UI("Ошибка загрузки моделей", "Unable to load models"), TRUE);
        return;
    }
    if (!code) {
        ready = TRUE;
        idle(TRUE);
        return;
    }
    if (code == 2) {
        if (mic && output == LIVE)
            partial(s);
        return;
    }
    processing = FALSE;
    size_t prefix = typed ? wcslen(typed) : 0;
    const wchar_t *part = output == LIVE ? segment(s) : s;
    if (discard)
        status(UI("Запись прервана", "Recording interrupted"), TRUE);
    else if (!*s)
        status(UI("Речь не распознана", "No speech detected"), FALSE);
    else if (field && part && (!typed || !wcsncmp(typed, part, prefix)) && sendText(part + prefix) && !incomplete)
        idle(FALSE);
    else if (copyText(window, s))
        status(UI("Скопировано в буфер", "Copied to clipboard"), output != COPY);
    else
        status(UI("Не удалось скопировать", "Could not copy text"), TRUE);
    clearTarget();
}
static HMENU choices(HMENU root, const wchar_t *title, int first, const wchar_t **items, int count,
                     int selected) {
    HMENU sub = CreatePopupMenu();
    for (int i = 0; i < count; i++)
        AppendMenuW(sub, MF_STRING | (i == selected ? MF_CHECKED : 0), first + i, items[i]);
    wchar_t label[100];
    swprintf(label, 100, L"%ls · %ls", title, items[selected]);
    AppendMenuW(root, MF_POPUP, (UINT_PTR)sub, label);
    return sub;
}
static void menu(void) {
    HMENU m = CreatePopupMenu();
    AppendMenuW(m, MF_GRAYED, 0, tray.szTip);
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    if (mic)
        AppendMenuW(m, MF_STRING, 1, UI("Остановить запись", "Stop recording"));
    if (!mic && !processing) {
        const wchar_t *languages[] = {L"Русский", L"English"};
        const wchar_t *modes[] = {UI("Удержание", "Hold to talk"), UI("Переключатель", "Toggle")};
        const wchar_t *outputs[] = {UI("Во время речи", "As you speak"),
                                    UI("После записи", "After recording"),
                                    UI("Только копировать", "Clipboard only")};
        choices(m, UI("Диктовка", "Dictation"), 10, languages, 2, en);
        choices(m, UI("Запись", "Recording"), 20, modes, 2, toggle);
        choices(m, UI("Ввод", "Output"), 30, outputs, 3, output);
        choices(m, UI("Клавиши", "Shortcut"), 40, names, 3, shortcut);
        AppendMenuW(m, MF_SEPARATOR, 0, NULL);
        AppendMenuW(m, focus ? MF_CHECKED : 0, 50, UI("Фокус на голосе", "Voice focus"));
        AppendMenuW(m, sound ? MF_CHECKED : 0, 51, UI("Звуковые сигналы", "Sound cues"));
        choices(m, UI("Интерфейс", "Interface"), 60, languages, 2, !ru);
    }
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, 0, 99, UI("Выйти", "Quit"));
    AppendMenuW(m, MF_GRAYED, 0, L"PepeKey 1.5.3");
    POINT p;
    GetCursorPos(&p);
    SetForegroundWindow(window);
    int cmd = TrackPopupMenu(m, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, window, NULL);
    DestroyMenu(m);
    PostMessageW(window, WM_NULL, 0, 0);
    if (cmd == 99) {
        DestroyWindow(window);
        return;
    }
    if (cmd == 1) {
        stop(FALSE);
        return;
    }
    if (!cmd || mic || processing)
        return;
    switch (cmd) {
    case 10:
    case 11:
        en = cmd - 10;
        break;
    case 20:
    case 21:
        toggle = cmd - 20;
        break;
    case 30:
    case 31:
    case 32:
        output = cmd - 30;
        break;
    case 40:
    case 41:
    case 42:
        if (!bindKey(cmd - 40)) {
            status(UI("Сочетание занято", "Shortcut unavailable"), TRUE);
            return;
        }
        break;
    case 50:
        focus = !focus;
        break;
    case 51:
        sound = !sound;
        break;
    case 60:
    case 61:
        ru = cmd == 60;
        break;
    }
    settings(TRUE);
    if (ready)
        idle(FALSE);
}
static LRESULT CALLBACK panelProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_TIMER) {
        frame(mic != NULL,speech_level());
        return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}
static LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (taskbar && msg == taskbar) {
        addTray();
        return 0;
    }
    switch (msg) {
    case TRAY:
        if (l == WM_RBUTTONUP || l == WM_LBUTTONUP)
            menu();
        return 0;
    case WM_HOTKEY:
        if (w == KEY_ID + shortcut) {
            if (mic && toggle)
                stop(FALSE);
            else
                start();
        }
        return 0;
    case WM_TIMER:
        if (w == WAIT_RELEASE && pendingFinal && (!modifiersHeld() || GetTickCount64() >= finalDeadline)) {
            KillTimer(window, WAIT_RELEASE);
            Reply *r = pendingFinal;
            pendingFinal = NULL;
            result(r->code, r->text);
            free(r);
        }
        if (mic && w == WATCH) {
            BOOL down = (GetAsyncKeyState(keys[shortcut]) & 0x8000) != 0;
            if (!shortcut)
                down =
                    down && (GetAsyncKeyState(VK_CONTROL) & 0x8000) && (GetAsyncKeyState(VK_MENU) & 0x8000);
            if ((!toggle && !down) || GetTickCount64() - started >= 300000)
                stop(FALSE);
        }
        return 0;
    case MM_WIM_DATA:
        if (mic && w == (WPARAM)mic && isBuffer(l)) {
            WAVEHDR *b = (WAVEHDR *)l;
            consume(b);
            if (waveInAddBuffer(mic, b, sizeof *b))
                stop(TRUE);
        }
        return 0;
    case WM_POWERBROADCAST:
        if (w == PBT_APMSUSPEND) {
            if (processing) discard = TRUE;
            stop(TRUE);
        }
        return TRUE;
    case RESULT: {
        Reply *r = takeReply();
        // The stop shortcut can still be down when recognition finishes.
        if (r && r->code == 1 && field && !discard && modifiersHeld() &&
            SetTimer(window, WAIT_RELEASE, 30, NULL)) {
            pendingFinal = r;
            finalDeadline = GetTickCount64() + 800;
            return 0;
        }
        if (r) {
            result(r->code, r->text);
            free(r);
        }
        return 0;
    }
    case WM_DESTROY:
        free(pendingFinal);
        closeInput(FALSE);
        hidePanel();
        clearTarget();
        if (bound)
            UnregisterHotKey(h, KEY_ID + shortcut);
        Shell_NotifyIconW(NIM_DELETE, &tray);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, msg, w, l);
}

// Offline smoke test. Never registers hotkeys, captures audio or sends input.
static int testAudio(const wchar_t *dir) {
    for (int lang = 0; lang < 2; lang++) {
        wchar_t file[MAX_PATH];
        if (swprintf(file, MAX_PATH, L"%ls\\test-%ls.wav", dir, lang ? L"en" : L"ru") < 0)
            return 5;
        HMMIO f = mmioOpenW(file, NULL, MMIO_READ | MMIO_ALLOCBUF);
        MMCKINFO riff = {.fccType = mmioFOURCC('W', 'A', 'V', 'E')},
                 part = {.ckid = mmioFOURCC('f', 'm', 't', ' ')};
        PCMWAVEFORMAT fmt;
        if (!f || mmioDescend(f, &riff, NULL, MMIO_FINDRIFF) ||
            mmioDescend(f, &part, &riff, MMIO_FINDCHUNK) ||
            mmioRead(f, (char *)&fmt, sizeof fmt) != sizeof fmt || fmt.wf.wFormatTag != WAVE_FORMAT_PCM ||
            fmt.wf.nSamplesPerSec != 16000 || fmt.wf.nChannels != 1 || fmt.wBitsPerSample != 16)
            return 6;
        mmioAscend(f, &part, 0);
        part.ckid = mmioFOURCC('d', 'a', 't', 'a');
        if (mmioDescend(f, &part, &riff, MMIO_FINDCHUNK))
            return 7;
        begin_session(lang, true);
        WAVEHDR b = {.lpData = (LPSTR)pcm[0]};
        for (DWORD left = part.cksize; left;) {
            DWORD n = min(left, sizeof pcm[0]);
            if (mmioRead(f, b.lpData, n) != (LONG)n)
                return 8;
            b.dwBytesRecorded = n;
            consume(&b);
            left -= n;
        }
        end_session();
        mmioClose(f, 0);
        MSG msg;
        int drafts = 0;
        while (GetMessageW(&msg, window, RESULT, RESULT) > 0) {
            Reply *r = takeReply();
            if (!r)
                continue;
            int code = r->code;
            wchar_t *s = r->text;
            if (code < 0)
                return 9;
            if (code == 1) {
                if (!drafts || !wcsstr(s, lang ? L"Hello" : L"проверка"))
                    return 10;
                free(r);
                break;
            }
            if (code == 2)
                drafts++;
            free(r);
        }
    }
    return 0;
}
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE prior, PWSTR args, int show) {
    (void)prior;
    (void)args;
    (void)show;
    int argc = 0;
    wchar_t **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    BOOL preview = argc == 2 && !wcscmp(argv[1], L"--preview");
    BOOL test = argc == 3 && !wcscmp(argv[1], L"--test");
    if (argc != 1 && !test && !preview)
        return 1;
    if (!test && !preview) {
        HANDLE single = CreateMutexW(NULL, FALSE, L"Local\\PepeKey.Tray");
        if (!single || GetLastError() == ERROR_ALREADY_EXISTS)
            return 0;
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSW cls = {.hInstance = instance, .lpfnWndProc = panelProc, .lpszClassName = L"PepeKeyIndicator"};
    if (!RegisterClassW(&cls))
        return 2;
    cls.lpfnWndProc = proc;
    cls.lpszClassName = L"PepeKeyTray";
    if (!RegisterClassW(&cls))
        return 2;
    window = CreateWindowW(cls.lpszClassName, L"PepeKey", WS_POPUP, 0, 0, 0, 0, NULL, NULL, instance, NULL);
    if (!window)
        return 3;
    if (preview) {
        HWND original = GetForegroundWindow();
        showPanel(original);
        if (!panel.window)
            return 11;
        for (int i = 0; i < 105 && panel.window; i++) {
            frame(i < 96,0.5 + 0.38 * sin(i * 0.19));
            if (i==32) {
                int center=(panel.size.cy/2)*panel.size.cx+panel.size.cx/2;
                if ((panel.pixels[center]>>24)<240 || panel.pixels[0] || !panel.motion.pose.gaze)
                    return 14;
            }
            if (panel.window && GetForegroundWindow() == panel.window)
                return 12;
            Sleep(33);
        }
        return panel.window ? 13 : 0;
    }
    wchar_t path[32768];
    char utf8[4 * 32768];
    DWORD len = GetModuleFileNameW(NULL, path, ARRAYSIZE(path));
    if (!len || len + 8 >= ARRAYSIZE(path))
        return 4;
    wcscpy(wcsrchr(path, L'\\') + 1, L"models");
    if (!WideCharToMultiByte(CP_UTF8, 0, path, -1, utf8, sizeof utf8, NULL, NULL))
        return 4;
    if (test) {
        initialize(utf8, report);
        return testAudio(argv[2]);
    }
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    CoCreateInstance(&CLSID_CUIAutomation, NULL, CLSCTX_INPROC_SERVER, &IID_IUIAutomation,
                     (void **)&automation);
    ru = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_RUSSIAN;
    en = !ru;
    toggle = focus = sound = TRUE;
    settings(FALSE);
    taskbar = RegisterWindowMessageW(L"TaskbarCreated");
    tray.cbSize = sizeof tray;
    tray.hWnd = window;
    tray.uID = 1;
    tray.uCallbackMessage = TRAY;
    tray.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    addTray();
    bindKey(shortcut);
    status(UI("Загрузка модели…", "Loading model…"), FALSE);
    initialize(utf8, report);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (automation)
        IUIAutomation_Release(automation);
    CoUninitialize();
    LocalFree(argv);
    return 0;
}
