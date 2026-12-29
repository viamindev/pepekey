// Run on an isolated desktop. All edit controls belong to this process.
// No microphone input or user preferences are used.
#include "main.c"
#include <assert.h>

static HWND control(DWORD style, int line) {
    HWND h = CreateWindowW(L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | style, 4, 4 + line * 24,
                           380, 22, foreground, NULL, GetModuleHandleW(NULL), NULL);
    assert(h);
    SetFocus(h);
    return h;
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0);
    assert(argc == 3 || (argc == 2 && !strcmp(argv[1], "--controls")));
    window =
        CreateWindowW(L"STATIC", L"Test", WS_POPUP, 0, 0, 0, 0, NULL, NULL, GetModuleHandleW(NULL), NULL);
    assert(window);
    for (int size = 16; size <= 32; size += 8) {
        for (TrayPose pose = TrayRest; pose <= TrayAlert; pose++) {
            HICON icon = frogIcon(pose, size);
            ICONINFO info;
            BITMAP bitmap;
            assert(icon && GetIconInfo(icon, &info) && info.fIcon);
            assert(GetObjectW(info.hbmColor, sizeof bitmap, &bitmap));
            assert(bitmap.bmWidth == size && bitmap.bmHeight == size);
            DeleteObject(info.hbmColor);
            DeleteObject(info.hbmMask);
            assert(DestroyIcon(icon));
        }
    }
    puts("Tray: four vector poses at 16, 24 and 32 pixels OK");
    assert(!validShortcut('A') && !validShortcut(MAKELONG('A', MOD_SHIFT)) && !validShortcut(VK_F12));
    assert(validShortcut(VK_F8) && validShortcut(MAKELONG('D', MOD_CONTROL | MOD_SHIFT)));
    assert(bindKey(MAKELONG('D', MOD_CONTROL | MOD_SHIFT)));
    assert(bindKey(MAKELONG('G', MOD_ALT | MOD_SHIFT)));
    assert(UnregisterHotKey(window, activeId));
    bound = FALSE;
    assert(CreateDialogParamW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(100), window, shortcutProc, 0));
    ShowWindow(picker, SW_SHOW);
    MSG key = {.hwnd = GetDlgItem(picker, IDOK), .message = WM_KEYDOWN, .wParam = VK_F7};
    assert(captureShortcut(&key) && candidate == VK_F7);
    SendMessageW(picker, WM_COMMAND, IDCANCEL, 0);
    assert(!picker && shortcut == MAKELONG('G', MOD_ALT | MOD_SHIFT));
    // Redirect HKCU so persistence and upgrade tests cannot touch real shortcuts.
    wchar_t temp[96];
    swprintf(temp, 96, L"Software\\PepeKeyTest-%lu", GetCurrentProcessId());
    HKEY root, prefs;
    DWORD made, old = 2;
    assert(!RegCreateKeyExW(HKEY_CURRENT_USER, temp, 0, NULL, REG_OPTION_VOLATILE, KEY_ALL_ACCESS, NULL,
                            &root, &made));
    assert(made == REG_CREATED_NEW_KEY);
    assert(!RegOverridePredefKey(HKEY_CURRENT_USER, root));
    assert(!RegCreateKeyExW(root, L"Software\\PepeKey", 0, NULL, REG_OPTION_VOLATILE, KEY_ALL_ACCESS, NULL,
                            &prefs, NULL));
    assert(!RegSetValueExW(prefs, L"Shortcut", 0, REG_DWORD, (BYTE *)&old, sizeof(old)));
    settings(FALSE);
    assert(shortcut == VK_F9);
    shortcut = MAKELONG('J', MOD_CONTROL | MOD_SHIFT);
    settings(TRUE);
    shortcut = 0;
    settings(FALSE);
    assert(shortcut == MAKELONG('J', MOD_CONTROL | MOD_SHIFT));
    RegCloseKey(prefs);
    assert(!RegOverridePredefKey(HKEY_CURRENT_USER, NULL));
    RegCloseKey(root);
    RegDeleteTreeW(HKEY_CURRENT_USER, temp);
    foreground = CreateWindowW(L"STATIC", L"PepeKey test", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 30, 30, 410, 180,
                               NULL, NULL, GetModuleHandleW(NULL), NULL);
    SetForegroundWindow(foreground);
    HWND a = control(0, 0);
    assert(GetForegroundWindow() == foreground);
    field = editable();
    assert(field.edit == a);
    wchar_t d1[] = L"Один два", d2[] = L"Один два три", buf[256];
    partial(d1);
    partial(d2);
    assert(GetWindowTextW(a, buf, 256) && !wcscmp(buf, d2));
    HWND b = control(0, 1);
    followField();
    assert(field.edit == b);
    assert(sendText(L"Hello\nмир", TRUE));
    assert(GetWindowTextW(b, buf, 256) && !wcscmp(buf, L"Hello мир"));
    SendMessageW(b, EM_SETSEL, 0, -1);
    assert(!sendText(L"no", TRUE));
    clearTarget();
    SetFocus(a);
    SetWindowTextW(a, L"Start | End");
    SendMessageW(a, EM_SETSEL, 6, 6);
    field = editable();
    wchar_t p1[] = L"Это травинки, спасибо.", p2[] = L"Это травинки, спасибо. провер";
    partial(p1);
    partial(p2);
    assert(writePart(L"Это проверка."));
    assert(GetWindowTextW(a, buf, 256) && !wcscmp(buf, L"Start Это проверка.| End"));
    clearTarget();
    SetWindowTextW(a, L"");
    field = editable();
    wchar_t a1[] = L"wrong word", a2[] = L"wrong words";
    partial(a1);
    partial(a2);
    SetWindowTextW(a, L"other words");
    SendMessageW(a, EM_SETSEL, 11, 11);
    assert(!writePart(L"fixed") && GetWindowTextW(a, buf, 256) && !wcscmp(buf, L"other words"));
    clearTarget();
    assert(LoadLibraryW(L"msftedit.dll"));
    HWND rich = CreateWindowW(L"RichEdit50W", L"header\r\n", WS_VISIBLE | WS_CHILD | ES_MULTILINE | 0x2000, 4,
                              4, 380, 70, foreground, NULL, GetModuleHandleW(NULL), NULL);
    assert(rich);
    SetFocus(rich);
    SendMessageW(rich, EM_SETSEL, 9999, 9999);
    field = editable();
    assert(field.edit == rich);
    wchar_t r1[] = L"wrong word", r2[] = L"wrong words";
    partial(r1);
    partial(r2);
    assert(typed && writePart(L"correct"));
    assert(GetWindowTextW(rich, buf, 256) && !wcscmp(buf, L"header\r\ncorrect"));
    clearTarget();
    DestroyWindow(rich);
    control(ES_PASSWORD, 2);
    assert(!editable().edit);
    control(ES_READONLY, 3);
    assert(!editable().edit);
    puts("Shortcut, native input, switching, password, read-only and selection checks OK");

    if (argc == 2)
        return 0;
    initialize(argv[1], report);
    BOOL longRun = getenv("PEPEKEY_LONG_TEST") != NULL;
    for (int lang = 0; lang < 2; lang++) {
        SetFocus(a);
        SetWindowTextW(a, L"");
        field = editable();
        assert(field.edit == a);
        char name[1024];
        snprintf(name, sizeof name, "%s/test-%s.wav", argv[2], lang ? "en" : "ru");
        FILE *f = fopen(name, "rb");
        assert(f);
        char id[4];
        uint32_t n = 0;
        fseek(f, 12, SEEK_SET);
        while (1) {
            assert(fread(id, 1, 4, f) == 4 && fread(&n, 4, 1, f) == 1);
            if (!memcmp(id, "data", 4))
                break;
            fseek(f, n + (n & 1), SEEK_CUR);
        }
        begin_session(lang, true);
        while (n) {
            WAVEHDR wave = {.lpData = (LPSTR)pcm[0], .dwBytesRecorded = min(n, sizeof pcm[0])};
            assert(fread(wave.lpData, 1, wave.dwBytesRecorded, f) == wave.dwBytesRecorded);
            consume(&wave);
            n -= wave.dwBytesRecorded;
        }
        fclose(f);
        end_session();
        MSG m;
        int drafts = 0, commits = 0;
        size_t committed = 0;
        if (longRun)
            assert(framesReceived > 300u * 16000u);
        framesReceived = 0;
        for (;;) {
            assert(GetMessageW(&m, NULL, 0, 0) > 0);
            if (m.hwnd != window || m.message != RESULT) {
                TranslateMessage(&m);
                DispatchMessageW(&m);
                continue;
            }
            Reply *r = takeReply();
            assert(r && r->code >= 0);
            int code = r->code;
            if (code == 2) {
                drafts++;
                partial(r->text);
                if (!hasField()) {
                    printf("Stopped typing at draft %d, field length %d, reason %d, focus %d\n",
                           drafts, GetWindowTextLengthW(a), problem, GetForegroundWindow() == foreground);
                    assert(hasField());
                }
            }
            if (code == 3) {
                commits++;
                assert(wcslen(r->text) >= committed);
                committed = wcslen(r->text);
            }
            if (code == 1) {
                printf("Before final: field %d / %zu units, %d drafts, %d commits\n",
                       GetWindowTextLengthW(a), wcslen(r->text), drafts, commits);
                assert(GetWindowTextLengthW(a) > 0);
                result(1, r->text);
            }
            free(r);
            if (code == 1)
                break;
        }
        assert(drafts && lastResult && wcsstr(lastResult, lang ? L"Hello" : L"проверка"));
        size_t length = wcslen(lastResult);
        wchar_t *actual = calloc(length + 2, sizeof(wchar_t));
        assert(actual && GetWindowTextW(a, actual, (int)length + 2) == (int)length);
        for (size_t i = 0; i < length; i++)
            assert(actual[i] == (lastResult[i] < 32 ? L' ' : lastResult[i]));
        if (longRun) {
            assert(commits > 25 && committed > 2400);
            assert(wcsstr(lastResult, lang ? L"Apple" : L"яблоко") || (lang && wcsstr(lastResult, L"apple")));
        }
        free(actual);
        printf("ASR -> Edit OK, language %d, %d drafts, %d commits, %zu characters\n", lang, drafts, commits,
               length);
    }
    DestroyWindow(foreground);
    DestroyWindow(window);
    return 0;
}
