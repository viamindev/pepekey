// Only append stable words. Never synthesize Return, backspaces or a blind paste.
#include <initguid.h>
#include <uiautomation.h>
static IUIAutomation *automation;
static IUIAutomationElement *field;
static HWND foreground;
static wchar_t *typed, *draft;

enum { LIVE, AFTER, COPY };
static void clearTarget(void) {
    if (field)
        IUIAutomationElement_Release(field);
    field = NULL;
    free(typed);
    typed = NULL;
    free(draft);
    draft = NULL;
}

static IUIAutomationElement *editable(void) {
    IUIAutomationElement *element = NULL;
    if (!automation || GetForegroundWindow() != foreground ||
        FAILED(IUIAutomation_GetFocusedElement(automation, &element)) || !element)
        return NULL;
    BOOL password = TRUE, focused = FALSE;
    CONTROLTYPEID type = 0;
    if (SUCCEEDED(IUIAutomationElement_get_CurrentIsPassword(element, &password)) && !password &&
        SUCCEEDED(IUIAutomationElement_get_CurrentHasKeyboardFocus(element, &focused)) && focused &&
        SUCCEEDED(IUIAutomationElement_get_CurrentControlType(element, &type)) &&
        (type == UIA_EditControlTypeId || type == UIA_DocumentControlTypeId ||
         type == UIA_ComboBoxControlTypeId))
        return element;
    IUIAutomationElement_Release(element);
    return NULL;
}
static BOOL sameField(void) {
    if (!field)
        return FALSE;
    IUIAutomationElement *current = editable();
    if (!current)
        return FALSE;
    BOOL same = FALSE;
    HRESULT hr = IUIAutomation_CompareElements(automation, field, current, &same);
    IUIAutomationElement_Release(current);
    return SUCCEEDED(hr) && same && GetForegroundWindow() == foreground;
}
static BOOL modifiersHeld(void) {
    return (GetAsyncKeyState(VK_CONTROL) | GetAsyncKeyState(VK_MENU) | GetAsyncKeyState(VK_SHIFT) |
            GetAsyncKeyState(VK_LWIN) | GetAsyncKeyState(VK_RWIN)) &
           0x8000;
}
static BOOL sendText(const wchar_t *text) {
    while (*text) {
        if (modifiersHeld() || !sameField())
            return FALSE;
        INPUT keys[64] = {0};
        UINT n = 0;
        while (*text && n < 62) {
            wchar_t c = *text++;
            keys[n].type = INPUT_KEYBOARD;
            keys[n].ki.wScan = c < 32 ? L' ' : c;
            keys[n].ki.dwFlags = KEYEVENTF_UNICODE;
            keys[n + 1] = keys[n];
            keys[n + 1].ki.dwFlags |= KEYEVENTF_KEYUP;
            n += 2;
            if (IS_HIGH_SURROGATE(c) && IS_LOW_SURROGATE(*text) && n == 62) {
                text--;
                n -= 2;
                break;
            }
        }
        if (SendInput(n, keys, sizeof(INPUT)) != n)
            return FALSE;
    }
    return TRUE;
}
static void partial(wchar_t *s) {
    if (!field || modifiersHeld())
        return;
    size_t cut = 0, previous = typed ? wcslen(typed) : 0;
    for (size_t i = 0; draft && s[i] && draft[i] == s[i]; i++)
        if (s[i] == L' ')
            cut = i;
    free(draft);
    draft = _wcsdup(s);
    if (cut <= previous || (typed && wcsncmp(typed, s, previous)))
        return;
    s[cut] = 0;
    wchar_t *next = _wcsdup(s);
    if (!next || !sendText(s + previous)) {
        free(next);
        clearTarget();
        return;
    }
    free(typed);
    typed = next;
}
static BOOL copyText(HWND owner, const wchar_t *text) {
    size_t bytes = (wcslen(text) + 1) * sizeof(wchar_t);
    HGLOBAL data = GlobalAlloc(GMEM_MOVEABLE, bytes);
    void *dest = data ? GlobalLock(data) : NULL;
    if (!dest) {
        GlobalFree(data);
        return FALSE;
    }
    memcpy(dest, text, bytes);
    GlobalUnlock(data);
    if (!OpenClipboard(owner)) {
        GlobalFree(data);
        return FALSE;
    }
    BOOL ok = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, data) != NULL;
    CloseClipboard();
    if (!ok)
        GlobalFree(data);
    return ok;
}
