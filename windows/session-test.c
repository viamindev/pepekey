// Isolated Windows CI desktop only. Drive the real tray message loop and hotkeys.
// Replace just the microphone/engine with deterministic recognition callbacks.
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define COBJMACROS
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <mmsystem.h>
#include <assert.h>

static int missFocus;
static BOOL queryFocus(DWORD tid, GUITHREADINFO *info) {
    if (missFocus) {
        missFocus--;
        SetLastError(ERROR_TIMEOUT);
        return FALSE;
    }
    return GetGUIThreadInfo(tid, info);
}
#define GetGUIThreadInfo queryFocus
#define waveInOpen(h, id, format, ...) ((void)(format), *(h) = (HWAVEIN)(UINT_PTR)1, MMSYSERR_NOERROR)
#define waveInPrepareHeader(...) MMSYSERR_NOERROR
#define waveInUnprepareHeader(...) ((void)0)
#define waveInAddBuffer(...) MMSYSERR_NOERROR
#define waveInStart(...) MMSYSERR_NOERROR
#define waveInReset(...) ((void)0)
#define waveInClose(...) ((void)0)
#define begin_session testBegin
#define end_session testEnd
#include "main.c"
#undef GetGUIThreadInfo

static const char *finalText;
void testBegin(bool english, bool filtered) {
    (void)english;
    (void)filtered;
}
void testEnd(void) { report(1, finalText); }

static HWND app, edit;
static DWORD pid;
static BOOL browser;
static int failures, sequence;
static void pump(int ms) {
    ULONGLONG until = GetTickCount64() + ms;
    for (;;) {
        MSG m;
        while (PeekMessageW(&m, NULL, 0, 0, PM_REMOVE)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        if (GetTickCount64() >= until)
            break;
        Sleep(5);
    }
}
static BOOL CALLBACK findApp(HWND h, LPARAM l) {
    DWORD id = 0;
    (void)l;
    GetWindowThreadProcessId(h, &id);
    if (id == pid && IsWindowVisible(h) && !GetWindow(h, GW_OWNER)) {
        wchar_t title[100];
        if (GetWindowTextW(h, title, ARRAYSIZE(title)) && (!browser || wcsstr(title, L"PepeQA-"))) {
            app = h;
            return FALSE;
        }
    }
    return TRUE;
}
static void keys(BOOL ctrl, BOOL alt, WORD key, BOOL up) {
    DWORD id;
    GetWindowThreadProcessId(app, &id);
    assert(id == pid && GetForegroundWindow() == app);
    INPUT events[3] = {0};
    int n = 0;
    if (ctrl)
        events[n++].ki.wVk = VK_CONTROL;
    if (alt)
        events[n++].ki.wVk = VK_MENU;
    events[n++].ki.wVk = key;
    if (up) {
        INPUT tmp = events[0];
        events[0] = events[n - 1];
        events[n - 1] = tmp;
    }
    for (int i = 0; i < n; i++) {
        events[i].type = INPUT_KEYBOARD;
        events[i].ki.dwFlags = up ? KEYEVENTF_KEYUP : 0;
    }
    assert(SendInput(n, events, sizeof(INPUT)) == (UINT)n);
}
static void tap(BOOL ctrl, BOOL alt, WORD key) {
    keys(ctrl, alt, key, FALSE);
    keys(ctrl, alt, key, TRUE);
}
static BOOL contains(const wchar_t *expected) {
    wchar_t text[512] = {0};
    for (int i = 0; i < 50; i++) {
        pump(10);
        if (browser) {
            wchar_t wanted[400];
            swprintf(wanted, ARRAYSIZE(wanted), L"PepeQA-%d-%ls-end", sequence, expected);
            GetWindowTextW(app, text, ARRAYSIZE(text));
            if (wcsstr(text, wanted))
                return TRUE;
        } else {
            SendMessageW(edit, WM_GETTEXT, ARRAYSIZE(text), (LPARAM)text);
            if (!wcscmp(text, expected))
                return TRUE;
        }
    }
    printf("Mismatch #%d: expected %zu chars, actual %zu. UI status: %ls\n", sequence, wcslen(expected),
           wcslen(text), tray.szTip);
    return FALSE;
}
static void reset(void) {
    if (browser) {
        if (sequence++)
            tap(FALSE, FALSE, VK_F2);
    } else {
        sequence++;
        SendMessageW(edit, WM_SETTEXT, 0, (LPARAM)L"");
    }
    assert(contains(L""));
}
static void draftText(const char *text) {
    report(2, text);
    pump(35);
}
static void run(int scenario) {
    reset();
    BOOL revised = scenario == 2, hold = scenario == 3;
    output = scenario == 1 ? AFTER : LIVE;
    toggle = !hold;
    assert(bindKey(hold ? VK_F8 : presets[0]));
    WORD key = LOWORD(shortcut);
    finalText = "Привет мир сегодня!";
    if (scenario == 4)
        missFocus = 1;
    keys(!hold, !hold, key, FALSE);
    for (int i = 0; !mic && i < 50; i++)
        pump(10);
    assert(mic && panel.window);
    if (!hasField() || sequence == 1)
        printf("Start #%d: native=%d UIA=%d caret=%d pending=%d problem=%d\n", sequence, !!field.edit, !!field.uia, field.caret, !!pendingHost, problem);
    if (!hold)
        keys(TRUE, TRUE, key, TRUE);
    pump(35);
    const char *first = revised ? "Другой мир" : "Привет мир";
    if (scenario == 5)
        missFocus = 1;
    draftText(first);
    draftText(first);
    draftText(first);
    draftText("Привет мир сегодня");
    draftText("Привет мир сегодня");
    draftText("Привет мир сегодня");
    if (scenario == 6) {
        report(3, "Привет мир");
        pump(50);
        if (!contains(L"Привет мир")) {
            printf("Live input missing before the stop shortcut\n");
            failures++;
        }
    }
    if (scenario == 7)
        missFocus = 4;
    if (!hold) {
        keys(TRUE, TRUE, key, FALSE);
        pump(45); // let the final callback arrive with Ctrl+Alt still held
    }
    keys(!hold, !hold, key, TRUE);
    for (int i = 0; (mic || processing) && i < 180; i++)
        pump(15);
    assert(!missFocus);
    assert(!mic && !processing && lastResult && !wcscmp(lastResult, L"Привет мир сегодня!"));
    if (!contains(L"Привет мир сегодня!")) {
        failures++;
        printf("Failed %s, scenario %d, session %d\n", browser ? "browser" : "Notepad", scenario, sequence);
    }
}
int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    assert(argc == 3 && getenv("GITHUB_ACTIONS") && !strcmp(getenv("GITHUB_ACTIONS"), "true"));
    pid = strtoul(argv[1], NULL, 10);
    browser = !strcmp(argv[2], "browser");
    assert(pid && (browser || !strcmp(argv[2], "notepad")));
    HINSTANCE inst = GetModuleHandleW(NULL);
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSW cls = {.lpfnWndProc = proc, .hInstance = inst, .lpszClassName = L"PepeKeyTest"};
    assert(RegisterClassW(&cls));
    window = CreateWindowW(cls.lpszClassName, L"Test", WS_POPUP, 0, 0, 0, 0, NULL, NULL, inst, NULL);
    assert(window);
    cls.lpfnWndProc = panelProc;
    cls.lpszClassName = L"PepeKeyIndicator";
    assert(RegisterClassW(&cls));
    assert(SUCCEEDED(CoInitializeEx(NULL, COINIT_MULTITHREADED)));
    assert(SUCCEEDED(CoCreateInstance(&CLSID_CUIAutomation, NULL, CLSCTX_INPROC_SERVER, &IID_IUIAutomation,
                                      (void **)&automation)) &&
           automation);
    for (int n = 0; !app && n < 180; n++) {
        EnumWindows(findApp, 0);
        pump(50);
    }
    assert(app);
    if (GetForegroundWindow() != app)
        SetForegroundWindow(app);
    pump(200);
    assert(GetForegroundWindow() == app);
    GUITHREADINFO info = {.cbSize = sizeof(info)};
    assert(GetGUIThreadInfo(GetWindowThreadProcessId(app, NULL), &info));
    edit = info.hwndFocus;
    wchar_t kind[100];
    assert(GetClassNameW(edit, kind, ARRAYSIZE(kind)));
    printf("%s focus class %ls\n", argv[2], kind);
    ready = TRUE;
    for (int i = 0; i < 8; i++)
        for (int j = 0; j < (browser ? 3 : 4); j++)
            run(i);
    printf("%s: %d / %d exact matches\n", argv[2], sequence - failures, sequence);
    DestroyWindow(window);
    IUIAutomation_Release(automation);
    CoUninitialize();
    return failures != 0;
}
