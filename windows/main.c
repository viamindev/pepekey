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

enum { TRAY = WM_APP + 1, RESULT, UPDATE_RESULT, WATCH = 2, WAIT_RELEASE, DAILY, KEY_ID = 10 };
static HWND window;
static NOTIFYICONDATAW tray;
#include "tray.h"
static UINT taskbar;
static BOOL ready, processing, discard, bound;
static DWORD ru, en, toggle, focus, sound, output, shortcut;
static HWAVEIN mic;
static HANDLE audioReady, audioStop, audioThread;
static size_t nextBuffer;
static WAVEHDR buffers[32];
static int16_t pcm[ARRAYSIZE(buffers)][640];
static wchar_t *lastResult;
static DWORD peak;
static ULONGLONG framesReceived;
#define UI(r, e) (ru ? L##r : L##e)

static void settings(BOOL save);
static void idle(BOOL notify);
#include "hotkey.h"
static void settings(BOOL save) {
    DWORD preset = 0, chord = save ? shortcut : 0;
    HKEY key;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\PepeKey", 0, NULL, 0, KEY_READ | KEY_WRITE, NULL, &key,
                        NULL))
        return;
    struct {
        const wchar_t *name;
        DWORD *value, max;
    } entries[] = {{L"RussianUI", &ru, 1},    {L"English", &en, 1},
                   {L"Toggle", &toggle, 1},   {L"Focus", &focus, 1},
                   {L"Sound", &sound, 1},     {L"Output", &output, COPY},
                   {L"Shortcut", &preset, 2}, {L"ShortcutChord", &chord, 0xffffffff}};
    for (size_t i = 0; i < ARRAYSIZE(entries); i++) {
        DWORD n = sizeof(DWORD), v;
        if (save && entries[i].value == &preset)
            continue;
        if (save)
            RegSetValueExW(key, entries[i].name, 0, REG_DWORD, (BYTE *)entries[i].value, n);
        else if (!RegGetValueW(key, NULL, entries[i].name, RRF_RT_REG_DWORD, NULL, &v, &n) &&
                 v <= entries[i].max)
            *entries[i].value = v;
    }
    if (!save)
        shortcut = validShortcut(chord) ? chord : presets[preset];
    RegCloseKey(key);
}
static void status(const wchar_t *s, BOOL notify) {
    formatShortcut(shortcut, shortcutName, ARRAYSIZE(shortcutName));
    tray.uFlags = NIF_TIP;
    refreshIcon(mic ? TrayListen : processing ? TrayThink : !bound || (!ready && notify) ? TrayAlert :
                !ready ? TrayThink : TrayRest);
    swprintf(tray.szTip, ARRAYSIZE(tray.szTip), L"PepeKey · %ls · %ls", s, shortcutName);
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
    refreshIcon(ownedIcon ? currentPose : TrayThink);
    Shell_NotifyIconW(NIM_ADD, &tray);
}
static void idle(BOOL notify) {
    status(!bound ? UI("Сочетание занято", "Shortcut unavailable") : UI("Готово", "Ready"), notify || !bound);
}
extern void update_pepekey(uint32_t, void (*)(int));
static BOOL checking, installing, manualCheck;
static int available;
static void updateReport(int code) { PostMessageW(window, UPDATE_RESULT, (WPARAM)(INT_PTR)code, 0); }
static void checkUpdates(BOOL manual) {
    if (checking || mic || processing || picker)
        return;
    checking = TRUE;
    manualCheck = manual;
    installing = manual && available > 0;
    if (installing)
        status(UI("Устанавливаю обновление…", "Installing update…"), FALSE);
    update_pepekey(installing ? available : 0, updateReport);
}
static void updateLabel(wchar_t *buf, size_t count) {
    if (available > 0 && !checking)
        swprintf(buf, count, UI("Обновить до %d.%d.%d и перезапустить", "Update to %d.%d.%d and restart"),
                 available >> 16, (available >> 8) & 255, available & 255);
    else
        lstrcpynW(buf,
                  installing ? UI("Устанавливаю…", "Installing…")
                  : checking ? UI("Проверяю…", "Checking…")
                             : UI("Проверить обновления", "Check for updates"),
                  (int)count);
}
// Messages only wake the UI. Keep ownership of engine strings inside the process.
typedef struct Reply {
    struct Reply *next;
    int code;
    wchar_t text[];
} Reply;
static SRWLOCK lock = SRWLOCK_INIT;
static Reply *head, *pendingFinal;
static Reply **tailSlot = &head;
static ULONGLONG finalDeadline;
static void report(int code, const char *s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    Reply *reply = calloc(1, sizeof(Reply) + n * sizeof(wchar_t));
    if (!reply)
        return;
    reply->code = code;
    MultiByteToWideChar(CP_UTF8, 0, s, -1, reply->text, n);
    AcquireSRWLockExclusive(&lock);
    // Keep only the newest consecutive preview while an editor is slow.
    // Its predecessor already owns a wake-up. Never skip commits or finals.
    Reply *last = *tailSlot;
    if (code == 2 && last && last->code == 2) {
        *tailSlot = reply;
        ReleaseSRWLockExclusive(&lock);
        free(last);
        return;
    }
    if (last)
        tailSlot = &last->next;
    *tailSlot = reply;
    ReleaseSRWLockExclusive(&lock);
    PostMessageW(window, RESULT, 0, 0);
}
static Reply *takeReply(void) {
    AcquireSRWLockExclusive(&lock);
    Reply *r = head;
    if (r) {
        head = r->next;
        if (tailSlot == &r->next)
            tailSlot = &head;
    }
    ReleaseSRWLockExclusive(&lock);
    return r;
}
static void consume(WAVEHDR *b) {
    float chunk[640];
    size_t n = min(b->dwBytesRecorded / 2, ARRAYSIZE(chunk));
    framesReceived += (DWORD)n;
    for (size_t i = 0; i < n; i++) {
        int sample = ((int16_t *)b->lpData)[i];
        if ((DWORD)abs(sample) > peak)
            peak = (DWORD)abs(sample);
        chunk[i] = sample / 32768.f;
    }
    if (n)
        samples(chunk, n);
}
// WinMM can signal once for several buffers. Drain completed buffers in
// capture order, independently of slow accessibility calls on the UI thread.
// Only this worker advances nextBuffer until closeInput joins it.
static DWORD WINAPI captureAudio(void *unused) {
    (void)unused;
    HANDLE events[] = {audioStop, audioReady};
    for (;;) {
        DWORD event = WaitForMultipleObjects(ARRAYSIZE(events), events, FALSE, INFINITE);
        if (event == WAIT_OBJECT_0)
            return 0;
        if (event != WAIT_OBJECT_0 + 1 || !ResetEvent(audioReady))
            return 1;
        for (size_t i = 0; i < ARRAYSIZE(buffers); i++) {
            WAVEHDR *b = &buffers[nextBuffer];
            if (!(b->dwFlags & WHDR_DONE))
                break;
            consume(b);
            b->dwBytesRecorded = 0;
            nextBuffer = (nextBuffer + 1) % ARRAYSIZE(buffers);
            if (waveInAddBuffer(mic, b, sizeof *b))
                return 1;
        }
    }
}
static BOOL closeInput(BOOL flush) {
    BOOL ok = TRUE;
    if (audioThread) {
        SetEvent(audioStop);
        WaitForSingleObject(audioThread, INFINITE);
        DWORD code;
        ok = GetExitCodeThread(audioThread, &code) && code == 0;
        CloseHandle(audioThread);
        audioThread = NULL;
    }
    if (mic) {
        // Reset returns queued buffers, including the last partial one.
        if (waveInReset(mic) != MMSYSERR_NOERROR)
            ok = FALSE;
        for (size_t i = 0; i < ARRAYSIZE(buffers); i++) {
            WAVEHDR *b = &buffers[(nextBuffer + i) % ARRAYSIZE(buffers)];
            if (flush && (b->dwFlags & WHDR_DONE) && b->dwBytesRecorded)
                consume(b);
            if (b->dwFlags & WHDR_PREPARED)
                waveInUnprepareHeader(mic, b, sizeof *b);
        }
        waveInClose(mic);
        mic = NULL;
    }
    if (audioReady)
        CloseHandle(audioReady);
    if (audioStop)
        CloseHandle(audioStop);
    audioReady = audioStop = NULL;
    return ok;
}
static void stop(BOOL cancel) {
    if (!mic)
        return;
    KillTimer(window, WATCH);
    BOOL captured = closeInput(!cancel);
    // A stop hotkey can beat the next WATCH tick after a device error.
    // Keep what was heard, but never auto-insert a truncated final result.
    if (!cancel && !captured)
        stopTyping(CAPTURE_FAILED);
    else if (!cancel && output == LIVE)
        followField();
    discard = cancel;
    processing = TRUE;
    end_session();
    if (sound && !cancel)
        PlaySoundW(L"SystemDefault", NULL, SND_ALIAS | SND_ASYNC | SND_NODEFAULT);
    status(UI("Распознаю…", "Transcribing…"), FALSE);
}
static void start(void) {
    if (!ready || processing || mic || installing)
        return;
    if (output != COPY)
        captureTarget();
    else {
        clearTarget();
        foreground = GetForegroundWindow();
    }
    WAVEFORMATEX fmt = {WAVE_FORMAT_PCM, 1, 16000, 32000, 2, 16, 0};
    nextBuffer = 0;
    ZeroMemory(buffers, sizeof buffers);
    audioStop = CreateEventW(NULL, TRUE, FALSE, NULL);
    audioReady = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (!audioStop || !audioReady)
        goto failed;
    if (waveInOpen(&mic, WAVE_MAPPER, &fmt, (DWORD_PTR)audioReady, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
        mic = NULL;
        goto failed;
    }
    for (size_t i = 0; i < ARRAYSIZE(buffers); i++) {
        WAVEHDR *b = &buffers[i];
        *b = (WAVEHDR){.lpData = (LPSTR)pcm[i], .dwBufferLength = sizeof pcm[i]};
        if (waveInPrepareHeader(mic, b, sizeof *b) || waveInAddBuffer(mic, b, sizeof *b))
            goto failed;
    }
    if (!ResetEvent(audioReady) || waveInStart(mic))
        goto failed;
    free(lastResult);
    lastResult = NULL;
    peak = 0;
    framesReceived = 0;
    begin_session(en, focus);
    audioThread = CreateThread(NULL, 0, captureAudio, NULL, 0, NULL);
    if (!audioThread || !SetTimer(window, WATCH, 25, NULL)) {
        stop(TRUE);
        return;
    }
    showPanel(foreground);
    if (sound)
        PlaySoundW(L"SystemAsterisk", NULL, SND_ALIAS | SND_ASYNC | SND_NODEFAULT);
    status((hasField() || pendingHost) ? UI("Идёт запись", "Recording")
                      : UI("Запись · Только копирование", "Recording · Clipboard only"),
           FALSE);
    return;
failed:
    closeInput(FALSE);
    clearTarget();
    status(UI("Проверьте доступ к микрофону", "Check microphone access"), TRUE);
}
static const wchar_t *clipboardStatus(void) {
    if (problem == CAPTURE_FAILED)
        return UI("Сбой микрофона · Записанная часть в буфере", "Microphone stopped · Partial transcript copied");
    if (output == COPY)
        return UI("Скопировано в буфер", "Copied to clipboard");
    switch (problem) {
    case MOVED:
        return UI("Фокус изменился · Текст в буфере", "Focus changed · Copied to clipboard");
    case SELECTED:
        return UI("Есть выделение · Текст в буфере", "Selection detected · Copied to clipboard");
    case PROTECTED_FIELD:
        return UI("Защищённое поле · Текст в буфере", "Protected field · Copied to clipboard");
    case BUSY:
        return UI("Поле недоступно · Текст в буфере", "Field unavailable · Copied to clipboard");
    case HELD:
        return UI("Клавиши зажаты · Текст в буфере", "Keys still held · Copied to clipboard");
    case UNCONFIRMED:
        return UI("Проверьте выделение · Полный текст в буфере", "Check selection · Full text copied");
    default:
        return UI("Проверьте поле · Полный текст в буфере", "Check the field · Full text copied");
    }
}
static void typingPaused(void) {
    status(UI("Ввод приостановлен · Итог в буфер", "Typing paused · Copy to clipboard"), FALSE);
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
    if (code == 2 || code == 3) {
        if (mic && output == LIVE) {
            BOOL attached = hasField();
            if (code == 3)
                confirmed(s);
            else
                partial(s);
            if (attached && !hasField())
                typingPaused();
        }
        return;
    }
    processing = FALSE;
    const wchar_t *part = output == LIVE ? segment(s) : s;
    if (!discard && *s) {
        free(lastResult);
        lastResult = _wcsdup(s);
    }
    if (discard)
        status(UI("Запись прервана", "Recording interrupted"), TRUE);
    else if (!*s && problem == CAPTURE_FAILED)
        status(UI("Сбой микрофона · Проверьте устройство", "Microphone stopped · Check your device"), TRUE);
    else if (!*s)
        status(!framesReceived || peak < 64
                   ? UI("Нет сигнала. Проверьте микрофон в Windows.",
                        "No signal. Check your Windows microphone.")
                   : UI("Речь не распознана. Проверьте язык диктовки и фокус на голосе.",
                        "No speech detected. Check dictation language and voice focus."),
               TRUE);
    else if (output != COPY && hasField() && part && deliverText(window, part, shortcut) && !incomplete) {
        if (clipboardUsed)
            status(UI("Вставка через Ctrl+V · Копия в буфере", "Ctrl+V sent · Copied to clipboard"), FALSE);
        else
            idle(FALSE);
    } else if (clipboardUsed && (GetClipboardOwner() != window || GetClipboardSequenceNumber() != pasteSequence))
        status(UI("Буфер изменился · Скопируйте текст из меню", "Clipboard changed · Copy text from menu"), TRUE);
    else if (copyText(window, s))
        status(clipboardStatus(), output != COPY || problem == CAPTURE_FAILED);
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
    if (!mic && !processing && !installing) {
        if (lastResult) {
            AppendMenuW(m, MF_STRING, 2, UI("Скопировать последний текст", "Copy last transcript"));
            AppendMenuW(m, MF_SEPARATOR, 0, NULL);
        }
        const wchar_t *languages[] = {L"Русский", L"English"};
        const wchar_t *modes[] = {UI("Удержание", "Hold to talk"), UI("Переключатель", "Toggle")};
        const wchar_t *outputs[] = {UI("Во время речи", "As you speak"),
                                    UI("После записи", "After recording"),
                                    UI("Только копировать", "Clipboard only")};
        choices(m, UI("Диктовка", "Dictation"), 10, languages, 2, en);
        choices(m, UI("Запись", "Recording"), 20, modes, 2, toggle);
        choices(m, UI("Ввод", "Output"), 30, outputs, 3, output);
        HMENU keys = CreatePopupMenu();
        AppendMenuW(keys, MF_STRING, 43, UI("Изменить сочетание…", "Change shortcut…"));
        AppendMenuW(keys, MF_SEPARATOR, 0, NULL);
        wchar_t label[128];
        for (size_t j = 0; j < ARRAYSIZE(presets); j++) {
            formatShortcut(presets[j], label, ARRAYSIZE(label));
            AppendMenuW(keys, shortcut == presets[j] ? MF_CHECKED : 0, 40 + j, label);
        }
        swprintf(label, ARRAYSIZE(label), L"%ls · %ls", UI("Клавиши", "Shortcut"), shortcutName);
        AppendMenuW(m, MF_POPUP, (UINT_PTR)keys, label);
        AppendMenuW(m, MF_SEPARATOR, 0, NULL);
        AppendMenuW(m, focus ? MF_CHECKED : 0, 50, UI("Фокус на голосе", "Voice focus"));
        AppendMenuW(m, sound ? MF_CHECKED : 0, 51, UI("Звуковые сигналы", "Sound cues"));
        choices(m, UI("Интерфейс", "Interface"), 60, languages, 2, !ru);
    }
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    wchar_t update[100];
    updateLabel(update, ARRAYSIZE(update));
    AppendMenuW(m, (checking || mic || processing) ? MF_GRAYED : 0, 80, update);
    AppendMenuW(m, installing ? MF_GRAYED : 0, 99, UI("Выйти", "Quit"));
    AppendMenuW(m, MF_GRAYED, 0, L"PepeKey 1.5.6");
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
    case 80:
        checkUpdates(TRUE);
        return;
    case 2:
        if (lastResult && copyText(window, lastResult))
            status(UI("Скопировано в буфер", "Copied to clipboard"), TRUE);
        else
            status(UI("Буфер занят. Попробуйте ещё раз.", "Clipboard busy. Try again."), TRUE);
        return;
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
    case 43:
        if (!CreateDialogParamW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(100), window, shortcutProc, 0))
            status(UI("Не удалось открыть настройки", "Could not open settings"), TRUE);
        else
            ShowWindow(picker, SW_SHOW);
        return;
    case 40:
    case 41:
    case 42:
        if (!bindKey(presets[cmd - 40])) {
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
// Only defer preflight. Once input has been dispatched, never replay a
// transcript on a timer. In particular, do not follow a new field after stop.
static BOOL waitForField(void) {
    if (discard || output == COPY)
        return FALSE;
    if (pendingHost && !recoverTarget())
        return pendingHost != NULL;
    if (!hasField())
        return FALSE;
    if (field.uia && modifiersHeld()) {
        problem = HELD;
        return TRUE;
    }
    if (sameField())
        return FALSE;
    if (problem == BUSY)
        return TRUE;
    stopTyping(problem ? problem : MOVED);
    return FALSE;
}
static LRESULT CALLBACK panelProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_TIMER) {
        frame(mic != NULL, speech_level());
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
    case WM_DISPLAYCHANGE:
    case WM_DPICHANGED:
        if (ownedIcon) {
            tray.uFlags = NIF_ICON;
            refreshIcon(currentPose);
            Shell_NotifyIconW(NIM_MODIFY, &tray);
        }
        return 0;
    case TRAY:
        if (l == WM_RBUTTONUP || l == WM_LBUTTONUP) {
            if (picker)
                SetForegroundWindow(picker);
            else
                menu();
        }
        return 0;
    case UPDATE_RESULT:
        if (!checking)
            return 0;
        checking = installing = FALSE;
        available = (int)(INT_PTR)w;
        if (available == -2)
            DestroyWindow(h);
        else if (manualCheck && !mic && !processing)
            status(available < 0 ? UI("Сбой обновления. Проверьте подключение и повторите.",
                                      "Update failed. Check your connection and retry.")
                   : available ? UI("Доступно обновление в меню PepeKey", "Update available in PepeKey menu")
                               : UI("Установлена последняя версия", "PepeKey is up to date"),
                   TRUE);
        return 0;
    case WM_HOTKEY:
        if (!picker && bound && w == (WPARAM)activeId) {
            if (mic && toggle)
                stop(FALSE);
            else
                start();
        }
        return 0;
    case WM_TIMER:
        if (w == DAILY)
            checkUpdates(FALSE);
        if (w == WAIT_RELEASE && pendingFinal) {
            if (waitForField()) {
                if (GetTickCount64() < finalDeadline)
                    return 0;
                stopTyping(problem ? problem : BUSY);
            }
            KillTimer(window, WAIT_RELEASE);
            Reply *r = pendingFinal;
            pendingFinal = NULL;
            result(r->code, r->text);
            free(r);
        }
        if (mic && w == WATCH) {
            if (audioThread && WaitForSingleObject(audioThread, 0) == WAIT_OBJECT_0) {
                stop(FALSE);
                return 0;
            }
            if (pendingHost)
                recoverTarget();
            BOOL down = GetAsyncKeyState(LOWORD(shortcut)) < 0 &&
                        (keyModifiers(TRUE) & HIWORD(shortcut)) == HIWORD(shortcut);
            if (!toggle && !down)
                stop(FALSE);
            else if (output == LIVE && previewDue && hasField()) {
                flushPreview();
                if (!hasField())
                    typingPaused();
            }
        }
        return 0;
    case WM_POWERBROADCAST:
        if (w == PBT_APMSUSPEND) {
            if (processing)
                discard = TRUE;
            stop(TRUE);
        }
        return TRUE;
    case RESULT: {
        Reply *r = takeReply();
        // The stop shortcut can still be down when recognition finishes.
        if (r && r->code == 1 && *r->text && waitForField() &&
            SetTimer(window, WAIT_RELEASE, 30, NULL)) {
            pendingFinal = r;
            finalDeadline = GetTickCount64() + 1800;
            return 0;
        }
        if (r) {
            result(r->code, r->text);
            free(r);
        }
        return 0;
    }
    case WM_DESTROY:
        free(lastResult);
        free(pendingFinal);
        closeInput(FALSE);
        hidePanel();
        clearTarget();
        if (bound)
            UnregisterHotKey(h, activeId);
        Shell_NotifyIconW(NIM_DELETE, &tray);
        if (ownedIcon)
            DestroyIcon(ownedIcon);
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
            frame(i < 96, 0.5 + 0.38 * sin(i * 0.19));
            if (i == 32) {
                int center = (panel.size.cy / 2) * panel.size.cx + panel.size.cx / 2;
                if ((panel.pixels[center] >> 24) < 240 || panel.pixels[0] || !panel.motion.pose.gaze)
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
    shortcut = presets[0];
    settings(FALSE);
    taskbar = RegisterWindowMessageW(L"TaskbarCreated");
    tray.cbSize = sizeof tray;
    tray.hWnd = window;
    tray.uID = 1;
    tray.uCallbackMessage = TRAY;
    tray.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(1));
    addTray();
    bindKey(shortcut);
    checkUpdates(FALSE);
    SetTimer(window, DAILY, 86400000, NULL);
    status(UI("Загрузка модели…", "Loading model…"), FALSE);
    initialize(utf8, report);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (captureShortcut(&msg))
            continue;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (automation)
        IUIAutomation_Release(automation);
    CoUninitialize();
    LocalFree(argv);
    return 0;
}
