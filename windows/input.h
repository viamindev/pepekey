// Only append stable words. Never synthesize Return, backspaces or a blind paste.
#include "../FieldBoundary.h"
#include <initguid.h>
#include <uiautomation.h>
static IUIAutomation *automation;
static IUIAutomationElement *field;
static HWND foreground;
static wchar_t *typed, *draft, *boundary, *lastTranscript;
static BOOL incomplete;
static void resetWords(void) {
    free(typed);
    typed = NULL;
    free(draft);
    draft = NULL;
}

enum { LIVE, AFTER, COPY };
static void clearTarget(void) {
    if (field)
        IUIAutomationElement_Release(field);
    field = NULL;
    resetWords();
    free(boundary);
    boundary = NULL;
    free(lastTranscript);
    lastTranscript = NULL;
    incomplete = FALSE;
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
// A tab into an existing field can select user text. Do not overwrite
// selections. Require a verifiable insertion point before changing controls.
static BOOL hasCaret(IUIAutomationElement *element) {
    IUIAutomationTextPattern *pattern = NULL;
    IUIAutomationTextRangeArray *ranges = NULL;
    IUIAutomationTextRange *range = NULL;
    int count = 0, comparison = 1;
    BOOL ok = SUCCEEDED(IUIAutomationElement_GetCurrentPatternAs(element, UIA_TextPatternId,
                        &IID_IUIAutomationTextPattern, (void **)&pattern)) && pattern &&
              SUCCEEDED(IUIAutomationTextPattern_GetSelection(pattern, &ranges)) && ranges &&
              SUCCEEDED(IUIAutomationTextRangeArray_get_Length(ranges, &count)) && count == 1 &&
              SUCCEEDED(IUIAutomationTextRangeArray_GetElement(ranges, 0, &range)) && range &&
              SUCCEEDED(IUIAutomationTextRange_CompareEndpoints(range, TextPatternRangeEndpoint_Start,
                        range, TextPatternRangeEndpoint_End, &comparison)) && !comparison;
    if (range) IUIAutomationTextRange_Release(range);
    if (ranges) IUIAutomationTextRangeArray_Release(ranges);
    if (pattern) IUIAutomationTextPattern_Release(pattern);
    return ok;
}
static const wchar_t *segment(const wchar_t *s) {
    if (!boundary) return s;
    size_t off = fieldOffset((const uint16_t*)boundary,wcslen(boundary),(const uint16_t*)s,wcslen(s));
    return off == SIZE_MAX ? NULL : s + off;
}
// lastTranscript includes updates deferred while a modifier is held.
// draft only contains updates eligible for typing, so it may be stale.
static void switchWords(void) {
    const wchar_t *expected = lastTranscript ? segment(lastTranscript) : L"";
    if (!expected || wcscmp(typed ? typed : L"", expected)) incomplete = TRUE;
    resetWords();
    free(boundary);
    boundary = lastTranscript ? _wcsdup(lastTranscript) : NULL;
    if (lastTranscript && !boundary) clearTarget();
}
static void followField(void) {
    if (!field) return;
    IUIAutomationElement *next = editable();
    BOOL same = FALSE;
    if (!next || FAILED(IUIAutomation_CompareElements(automation,field,next,&same)) ||
        (!same && !hasCaret(next))) {
        if (next) IUIAutomationElement_Release(next);
        clearTarget();
        return;
    }
    if (same) {
        IUIAutomationElement_Release(next);
        return;
    }
    IUIAutomationElement_Release(field);
    field = next;
    switchWords();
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
static void partial(wchar_t *text) {
    followField();
    if (!field) return;
    const wchar_t *part = segment(text);
    if (!part) return;
    wchar_t *copy = _wcsdup(text);
    if (!copy) {clearTarget();return;}
    free(lastTranscript);
    lastTranscript = copy;
    wchar_t *s = text + (part - text);
    if (modifiersHeld())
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
