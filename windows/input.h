// Only revise a native edit when the caret and our previous text still match.
// Other providers are append-only. Never synthesize Return, backspaces or a blind paste.
#include "../FieldBoundary.h"
#include <initguid.h>
#include <uiautomation.h>
static IUIAutomation *automation;
typedef struct {
    HWND edit;
    IUIAutomationElement *uia;
} Field;
static Field field;
static BOOL hasField(void) { return field.edit || field.uia; }
static void releaseField(Field *target) {
    if (target->uia)
        IUIAutomationElement_Release(target->uia);
    *target = (Field){0};
}
static HWND foreground;
static wchar_t *typed, *draft, *boundary, *lastTranscript;
static BOOL incomplete;
static DWORD typedEnd = MAXDWORD;
static wchar_t *olderDraft;
static void resetWords(void) {
    typedEnd = MAXDWORD;
    free(olderDraft);
    olderDraft = NULL;
    free(typed);
    typed = NULL;
    free(draft);
    draft = NULL;
}

enum { LIVE, AFTER, COPY };
static void clearTarget(void) {
    releaseField(&field);
    resetWords();
    free(boundary);
    boundary = NULL;
    free(lastTranscript);
    lastTranscript = NULL;
    incomplete = FALSE;
}

// Standard controls have their own focus and selection API. This also works
// if UI Automation is unavailable or the provider reports a parent element.
static BOOL editMessage(HWND edit, UINT msg, WPARAM w, LPARAM l, DWORD_PTR *result) {
    return SendMessageTimeoutW(edit, msg, w, l, SMTO_ABORTIFHUNG | SMTO_BLOCK | SMTO_ERRORONEXIT, 300,
                               result) != 0;
}
static BOOL insertionPoint(HWND edit, DWORD *pos) {
    DWORD start = MAXDWORD, end = MAXDWORD;
    DWORD_PTR ignored = 0;
    if (!editMessage(edit, EM_GETSEL, (WPARAM)&start, (LPARAM)&end, &ignored) || start == MAXDWORD ||
        start != end)
        return FALSE;
    if (pos)
        *pos = start;
    return TRUE;
}
static BOOL standardEdit(const wchar_t *kind) {
    return (!_wcsicmp(kind, L"Edit") || !_wcsicmp(kind, L"RichEdit") || !_wcsicmp(kind, L"RichEdit20W") ||
            !_wcsicmp(kind, L"RichEdit50W") || !_wcsicmp(kind, L"RichEditD2DPT") ||
            !_wcsicmp(kind, L"RichEditD2D"));
}
static BOOL writableValue(IUIAutomationElement *e) {
    IUIAutomationValuePattern *value = NULL;
    BOOL readOnly = TRUE;
    if (SUCCEEDED(IUIAutomationElement_GetCurrentPatternAs(
            e, UIA_ValuePatternId, &IID_IUIAutomationValuePattern, (void **)&value)) &&
        value) {
        HRESULT hr = IUIAutomationValuePattern_get_CurrentIsReadOnly(value, &readOnly);
        IUIAutomationValuePattern_Release(value);
        return SUCCEEDED(hr) && !readOnly;
    }
    return FALSE;
}
static Field editable(void) {
    Field none = {0};
    if (!foreground || GetForegroundWindow() != foreground)
        return none;
    GUITHREADINFO info = {.cbSize = sizeof info};
    DWORD thread = GetWindowThreadProcessId(foreground, NULL);
    if (!thread || !GetGUIThreadInfo(thread, &info) || !info.hwndFocus ||
        GetAncestor(info.hwndFocus, GA_ROOT) != foreground)
        return none;
    HWND h = info.hwndFocus;
    wchar_t kind[64];
    if (GetClassNameW(h, kind, ARRAYSIZE(kind)) && standardEdit(kind)) {
        DWORD_PTR mask = 1;
        if (!IsWindowEnabled(h) || !IsWindowVisible(h) ||
            (GetWindowLongPtrW(h, GWL_STYLE) & (ES_PASSWORD | ES_READONLY)) ||
            (!_wcsicmp(kind, L"Edit") && (GetWindowLongPtrW(h, GWL_STYLE) & ES_NUMBER)) ||
            !editMessage(h, EM_GETPASSWORDCHAR, 0, 0, &mask) || mask || !insertionPoint(h, NULL))
            return none;
        return (Field){.edit = h};
    }
    IUIAutomationElement *element = NULL;
    if (!automation || FAILED(IUIAutomation_GetFocusedElement(automation, &element)) || !element)
        return none;
    BOOL password = TRUE, focused = FALSE, enabled = FALSE;
    CONTROLTYPEID type = 0;
    if (SUCCEEDED(IUIAutomationElement_get_CurrentIsPassword(element, &password)) && !password &&
        SUCCEEDED(IUIAutomationElement_get_CurrentHasKeyboardFocus(element, &focused)) && focused &&
        SUCCEEDED(IUIAutomationElement_get_CurrentIsEnabled(element, &enabled)) && enabled &&
        SUCCEEDED(IUIAutomationElement_get_CurrentControlType(element, &type)) &&
        (type == UIA_EditControlTypeId || type == UIA_DocumentControlTypeId ||
         ((type == UIA_ComboBoxControlTypeId || type == UIA_CustomControlTypeId ||
           type == UIA_PaneControlTypeId) &&
          writableValue(element))))
        return (Field){.uia = element};
    IUIAutomationElement_Release(element);
    return none;
}
static BOOL compareFields(Field a, Field b, BOOL *same) {
    if ((!a.edit && !a.uia) || (!b.edit && !b.uia))
        return FALSE;
    if (a.edit || b.edit) {
        *same = a.edit == b.edit;
        return TRUE;
    }
    return SUCCEEDED(IUIAutomation_CompareElements(automation, a.uia, b.uia, same));
}
static BOOL sameField(void) {
    Field current = editable();
    BOOL same = FALSE;
    BOOL ok = compareFields(field, current, &same) && same;
    releaseField(&current);
    return ok && GetForegroundWindow() == foreground;
}
// A tab into an existing field can select user text. Do not overwrite
// selections. Require a verifiable insertion point before changing controls.
static BOOL hasCaret(IUIAutomationElement *element) {
    IUIAutomationTextPattern *pattern = NULL;
    IUIAutomationTextRangeArray *ranges = NULL;
    IUIAutomationTextRange *range = NULL;
    int count = 0, comparison = 1;
    BOOL ok = SUCCEEDED(IUIAutomationElement_GetCurrentPatternAs(
                  element, UIA_TextPatternId, &IID_IUIAutomationTextPattern, (void **)&pattern)) &&
              pattern && SUCCEEDED(IUIAutomationTextPattern_GetSelection(pattern, &ranges)) && ranges &&
              SUCCEEDED(IUIAutomationTextRangeArray_get_Length(ranges, &count)) && count == 1 &&
              SUCCEEDED(IUIAutomationTextRangeArray_GetElement(ranges, 0, &range)) && range &&
              SUCCEEDED(IUIAutomationTextRange_CompareEndpoints(range, TextPatternRangeEndpoint_Start, range,
                                                                TextPatternRangeEndpoint_End, &comparison)) &&
              !comparison;
    if (range)
        IUIAutomationTextRange_Release(range);
    if (ranges)
        IUIAutomationTextRangeArray_Release(ranges);
    if (pattern)
        IUIAutomationTextPattern_Release(pattern);
    return ok;
}
static const wchar_t *segment(const wchar_t *s) {
    if (!boundary)
        return s;
    size_t off = fieldOffset((const uint16_t *)boundary, wcslen(boundary), (const uint16_t *)s, wcslen(s));
    return off == SIZE_MAX ? NULL : s + off;
}
// lastTranscript includes updates deferred while a modifier is held.
// draft only contains updates eligible for typing, so it may be stale.
static void switchWords(void) {
    const wchar_t *expected = lastTranscript ? segment(lastTranscript) : L"";
    if (!expected || wcscmp(typed ? typed : L"", expected))
        incomplete = TRUE;
    resetWords();
    free(boundary);
    boundary = lastTranscript ? _wcsdup(lastTranscript) : NULL;
    if (lastTranscript && !boundary)
        clearTarget();
}
static void followField(void) {
    if (!hasField())
        return;
    Field next = editable();
    BOOL same = FALSE;
    if (!compareFields(field, next, &same) || (!same && !next.edit && !hasCaret(next.uia))) {
        releaseField(&next);
        clearTarget();
        return;
    }
    if (same) {
        releaseField(&next);
        return;
    }
    releaseField(&field);
    field = next;
    switchWords();
}
static BOOL modifiersHeld(void) {
    return (GetAsyncKeyState(VK_CONTROL) | GetAsyncKeyState(VK_MENU) | GetAsyncKeyState(VK_SHIFT) |
            GetAsyncKeyState(VK_LWIN) | GetAsyncKeyState(VK_RWIN)) &
           0x8000;
}
static BOOL sendText(const wchar_t *text) {
    if (field.edit && *text) {
        DWORD before, after;
        DWORD_PTR ignored;
        if (!sameField() || !insertionPoint(field.edit, &before) || (typed && before != typedEnd))
            return FALSE;
        wchar_t *line = _wcsdup(text);
        if (!line)
            return FALSE;
        for (wchar_t *c = line; *c; c++)
            if (*c < 32)
                *c = L' ';
        BOOL ok = GetForegroundWindow() == foreground &&
                  editMessage(field.edit, EM_REPLACESEL, TRUE, (LPARAM)line, &ignored) &&
                  insertionPoint(field.edit, &after) && after == before + wcslen(line);
        if (ok)
            typedEnd = after;
        free(line);
        return ok;
    }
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
static BOOL rangeMatches(HWND h, DWORD first, DWORD last) {
    DWORD a = MAXDWORD, b = MAXDWORD;
    DWORD_PTR ignored = 0;
    return editMessage(h, EM_GETSEL, (WPARAM)&a, (LPARAM)&b, &ignored) && a == first && b == last;
}
static BOOL writePart(const wchar_t *text) {
    size_t n = typed ? wcslen(typed) : 0;
    if (!n || !wcsncmp(typed, text, n))
        return sendText(text + n);
    HWND h = field.edit;
    if (!h || typedEnd == MAXDWORD || typedEnd < n || !sameField() || !rangeMatches(h, typedEnd, typedEnd))
        return FALSE;
    DWORD_PTR length = 0, copied = 0, ignored = 0;
    if (!editMessage(h, WM_GETTEXTLENGTH, 0, 0, &length) || length < typedEnd || length > 1024 * 1024)
        return FALSE;
    wchar_t *buffer = calloc(length + 1, sizeof(wchar_t));
    if (!buffer)
        return FALSE;
    DWORD first = typedEnd - (DWORD)n;
    wchar_t kind[64];
    BOOL matches = GetClassNameW(h, kind, ARRAYSIZE(kind)) &&
                   editMessage(h, WM_GETTEXT, length + 1, (LPARAM)buffer, &copied) && copied <= length;
    // RichEdit 2+ uses a single CR in selection positions, while WM_GETTEXT
    // expands a paragraph to CRLF. Plain Edit and RichEdit 1 count both units.
    if (matches && _wcsicmp(kind, L"Edit") && _wcsicmp(kind, L"RichEdit")) {
        size_t used = 0;
        for (size_t i = 0; i < copied; i++) {
            buffer[used++] = buffer[i];
            if (buffer[i] == L'\r' && i + 1 < copied && buffer[i + 1] == L'\n')
                i++;
        }
        copied = used;
    }
    matches = matches && copied >= typedEnd;
    for (size_t i = 0; matches && i < n; i++)
        matches = buffer[first + i] == (typed[i] < 32 ? L' ' : typed[i]);
    free(buffer);
    if (!matches)
        return FALSE;
    wchar_t *replacement = _wcsdup(text);
    if (!replacement)
        return FALSE;
    for (wchar_t *c = replacement; *c; c++)
        if (*c < 32)
            *c = L' ';
    GUITHREADINFO info = {.cbSize = sizeof info};
    DWORD after;
    BOOL ok = sameField() && rangeMatches(h, typedEnd, typedEnd) &&
              editMessage(h, EM_SETSEL, first, typedEnd, &ignored) && rangeMatches(h, first, typedEnd) &&
              GetForegroundWindow() == foreground &&
              GetGUIThreadInfo(GetWindowThreadProcessId(foreground, NULL), &info) && info.hwndFocus == h &&
              editMessage(h, EM_REPLACESEL, TRUE, (LPARAM)replacement, &ignored) &&
              insertionPoint(h, &after) && after == first + wcslen(replacement);
    if (ok)
        typedEnd = after;
    else if (rangeMatches(h, first, typedEnd))
        editMessage(h, EM_SETSEL, typedEnd, typedEnd, &ignored);
    free(replacement);
    return ok;
}
static void partial(wchar_t *text) {
    followField();
    if (!hasField())
        return;
    const wchar_t *part = segment(text);
    if (!part)
        return;
    wchar_t *copy = _wcsdup(text);
    if (!copy) {
        clearTarget();
        return;
    }
    free(lastTranscript);
    lastTranscript = copy;
    wchar_t *s = text + (part - text);
    if (!field.edit && modifiersHeld())
        return;
    size_t cut = 0, previous = typed ? wcslen(typed) : 0;
    for (size_t i = 0; draft && s[i] && draft[i] == s[i]; i++) {
        // With no safe revision API wait for a third matching draft.
        if (!field.edit && (!olderDraft || olderDraft[i] != s[i]))
            break;
        if (s[i] == L' ')
            cut = i;
    }
    free(olderDraft);
    olderDraft = draft;
    draft = _wcsdup(s);
    if (cut <= previous || (!field.edit && typed && wcsncmp(typed, s, previous)))
        return;
    s[cut] = 0;
    wchar_t *next = _wcsdup(s);
    if (!next || !writePart(s)) {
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
