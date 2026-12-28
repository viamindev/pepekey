// A single registry DWORD keeps the virtual key and its modifiers together.
static const DWORD presets[] = {MAKELONG(VK_SPACE, MOD_CONTROL | MOD_ALT), VK_F8, VK_F9};
static wchar_t shortcutName[96];
static HWND picker;
static DWORD candidate;
static int activeId = KEY_ID;

static BOOL validShortcut(DWORD chord) {
    UINT k = LOWORD(chord), m = HIWORD(chord);
    if ((m & ~(MOD_CONTROL | MOD_SHIFT | MOD_ALT | MOD_WIN)) || k == VK_F12)
        return FALSE;
    if (k >= VK_F1 && k <= VK_F24)
        return TRUE;
    if (!(m & (MOD_CONTROL | MOD_ALT | MOD_WIN)))
        return FALSE;
    return (k >= '0' && k <= '9') || (k >= 'A' && k <= 'Z') || (k >= VK_NUMPAD0 && k <= VK_DIVIDE) ||
           (k >= VK_SPACE && k <= VK_DOWN) || (k >= VK_OEM_1 && k <= VK_OEM_3) ||
           (k >= VK_OEM_4 && k <= VK_OEM_8) || k == VK_OEM_102 || k == VK_INSERT || k == VK_DELETE ||
           k == VK_RETURN || k == VK_BACK;
}
static void formatShortcut(DWORD chord, wchar_t *buf, size_t count) {
    UINT k = LOWORD(chord), m = HIWORD(chord);
    wchar_t key[48] = {0};
    LONG scan = MapVirtualKeyW(k, MAPVK_VK_TO_VSC_EX);
    if ((k >= VK_PRIOR && k <= VK_DOWN) || k == VK_INSERT || k == VK_DELETE || k == VK_DIVIDE)
        scan |= 0x100;
    if (k >= 'A' && k <= 'Z')
        key[0] = (wchar_t)k;
    else if (k >= VK_F1 && k <= VK_F24)
        swprintf(key, 48, L"F%u", k - VK_F1 + 1);
    else if (k == VK_SPACE)
        wcscpy(key, UI("Пробел", "Space"));
    else if (!GetKeyNameTextW((scan & 0x1ff) << 16, key, 48))
        swprintf(key, 48, L"VK %u", k);
    swprintf(buf, count, L"%ls%ls%ls%ls%ls", m & MOD_CONTROL ? L"Ctrl + " : L"",
             m & MOD_ALT ? L"Alt + " : L"", m & MOD_SHIFT ? L"Shift + " : L"", m & MOD_WIN ? L"Win + " : L"",
             key);
}
static BOOL bindKey(DWORD chord) {
    if (!validShortcut(chord))
        return FALSE;
    if (bound && shortcut == chord)
        return TRUE;
    int next = activeId == KEY_ID ? KEY_ID + 1 : KEY_ID;
    if (!RegisterHotKey(window, next, HIWORD(chord) | MOD_NOREPEAT, LOWORD(chord)))
        return FALSE;
    if (bound)
        UnregisterHotKey(window, activeId);
    bound = TRUE;
    activeId = next;
    shortcut = chord;
    return TRUE;
}
static UINT keyModifiers(BOOL async) {
    short(WINAPI * state)(int) = async ? GetAsyncKeyState : GetKeyState;
    return (state(VK_CONTROL) < 0 ? MOD_CONTROL : 0) | (state(VK_MENU) < 0 ? MOD_ALT : 0) |
           (state(VK_SHIFT) < 0 ? MOD_SHIFT : 0) | (state(VK_LWIN) < 0 || state(VK_RWIN) < 0 ? MOD_WIN : 0);
}
static void showChord(HWND h, DWORD chord) {
    wchar_t name[96];
    candidate = validShortcut(chord) ? chord : 0;
    EnableWindow(GetDlgItem(h, IDOK), candidate != 0);
    if (candidate)
        formatShortcut(candidate, name, ARRAYSIZE(name));
    SetDlgItemTextW(h, 101, candidate ? name : UI("Добавьте Ctrl, Alt или Win", "Add Ctrl, Alt or Win"));
    SetDlgItemTextW(
        h, 102,
        UI("Нажмите сочетание или клавишу F1–F24 (кроме F12).", "Press a shortcut or F1–F24 (except F12)."));
}
static INT_PTR CALLBACK shortcutProc(HWND h, UINT msg, WPARAM w, LPARAM l) {
    (void)l;
    if (msg == WM_INITDIALOG) {
        picker = h;
        SetWindowTextW(h, UI("PepeKey · Сочетание для диктовки", "PepeKey · Dictation shortcut"));
        SetDlgItemTextW(h, IDOK, UI("Сохранить", "Save"));
        SetDlgItemTextW(h, IDCANCEL, UI("Отмена", "Cancel"));
        showChord(h, shortcut);
        return TRUE;
    }
    if (msg == WM_COMMAND && LOWORD(w) == IDOK) {
        if (!candidate)
            return TRUE;
        if (!bindKey(candidate)) {
            SetDlgItemTextW(
                h, 102, UI("Сочетание занято. Нажмите другое.", "Shortcut unavailable. Press another one."));
            return TRUE;
        }
        settings(TRUE);
        if (ready)
            idle(FALSE);
        DestroyWindow(h);
        return TRUE;
    }
    if (msg == WM_CLOSE || (msg == WM_COMMAND && LOWORD(w) == IDCANCEL)) {
        DestroyWindow(h);
        return TRUE;
    }
    if (msg == WM_DESTROY)
        picker = NULL;
    return FALSE;
}
static BOOL captureShortcut(MSG *msg) {
    if (!picker || (msg->hwnd != picker && !IsChild(picker, msg->hwnd)))
        return FALSE;
    if (msg->message == WM_KEYDOWN || msg->message == WM_SYSKEYDOWN) {
        UINT k = (UINT)msg->wParam, m = keyModifiers(FALSE);
        if (k == VK_SHIFT || k == VK_MENU || k == VK_CONTROL || k == VK_LWIN || k == VK_RWIN)
            return TRUE;
        if (k != VK_ESCAPE && k != VK_TAB && !(!m && (k == VK_RETURN || k == VK_SPACE)) &&
            !(m == MOD_ALT && k == VK_F4)) {
            if (!(msg->lParam & (1L << 30)))
                showChord(picker, MAKELONG(k, m));
            return TRUE;
        }
    }
    return IsDialogMessageW(picker, msg);
}
