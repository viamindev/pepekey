// Only revise an edit when the caret and our previous text still match.
// Other providers are append-only. Never synthesize Return, backspaces or a blind paste.
#include "../FieldBoundary.h"
#include <initguid.h>
#include <uiautomation.h>
static IUIAutomation *automation;
typedef struct {
    HWND edit;
    IUIAutomationElement *uia;
    BOOL caret;
} Field;
static Field field;
static BOOL hasField(void) { return field.edit || field.uia; }
static void releaseField(Field *target) {
    if (target->uia)
        IUIAutomationElement_Release(target->uia);
    *target = (Field){0};
}
static HWND foreground, pendingHost;
static DWORD targetPid;
static ULONGLONG acquireUntil;
typedef enum {
    NO_PROBLEM,
    BUSY,
    MOVED,
    PROTECTED_FIELD,
    SELECTED,
    REFUSED,
    HELD,
    UNCONFIRMED,
    CAPTURE_FAILED
} InputProblem;
static InputProblem problem;
static wchar_t *typed, *draft, *boundary, *lastTranscript;
static BOOL incomplete, clipboardUsed;
static DWORD pasteSequence;
static DWORD typedEnd = MAXDWORD;
static int previewRetries;
static ULONGLONG previewDue;
static void resetWords(void) {
    typedEnd = MAXDWORD;
    previewRetries = 0;
    previewDue = 0;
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
    incomplete = clipboardUsed = FALSE;
    problem = NO_PROBLEM;
    pendingHost = NULL;
    targetPid = 0;
}
static void stopTyping(InputProblem reason) {
    clearTarget();
    problem = reason;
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
typedef enum { VALUE_UNKNOWN, VALUE_READONLY, VALUE_WRITABLE } ValueState;
static ValueState valueState(IUIAutomationElement *e) {
    IUIAutomationValuePattern *value = NULL;
    BOOL readOnly = TRUE;
    if (SUCCEEDED(IUIAutomationElement_GetCurrentPatternAs(
            e, UIA_ValuePatternId, &IID_IUIAutomationValuePattern, (void **)&value)) &&
        value) {
        HRESULT hr = IUIAutomationValuePattern_get_CurrentIsReadOnly(value, &readOnly);
        IUIAutomationValuePattern_Release(value);
        if (SUCCEEDED(hr))
            return readOnly ? VALUE_READONLY : VALUE_WRITABLE;
    }
    return VALUE_UNKNOWN;
}

// Return just the active selection, never the whole UI Automation document.
static IUIAutomationTextRange *selection(IUIAutomationElement *element, BOOL *collapsed) {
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
                                                                TextPatternRangeEndpoint_End, &comparison));
    if (ranges)
        IUIAutomationTextRangeArray_Release(ranges);
    if (pattern)
        IUIAutomationTextPattern_Release(pattern);
    if (!ok && range) {
        IUIAutomationTextRange_Release(range);
        range = NULL;
    }
    *collapsed = ok && !comparison;
    return range;
}
static ValueState rangeState(IUIAutomationTextRange *range) {
    VARIANT flag;
    VariantInit(&flag);
    ValueState state = VALUE_UNKNOWN;
    if (SUCCEEDED(IUIAutomationTextRange_GetAttributeValue(range, UIA_IsReadOnlyAttributeId, &flag)) &&
        V_VT(&flag) == VT_BOOL)
        state = V_BOOL(&flag) ? VALUE_READONLY : VALUE_WRITABLE;
    VariantClear(&flag);
    return state;
}
static HWND focusWindow(void) {
    DWORD pid = 0;
    HWND active = GetForegroundWindow();
    DWORD thread = GetWindowThreadProcessId(foreground, &pid);
    if (!thread || (active && active != foreground) || (targetPid && targetPid != pid)) {
        problem = MOVED;
        return NULL;
    }
    problem = BUSY;
    if (!active)
        return NULL;
    GUITHREADINFO info = {.cbSize = sizeof info};
    // A transient failure querying the window thread must not end dictation.
    // The foreground queue is another source, with the same root check below.
    if (!GetGUIThreadInfo(thread, &info) && !GetGUIThreadInfo(0, &info))
        return NULL;
    if (!info.hwndFocus || GetAncestor(info.hwndFocus, GA_ROOT) != foreground ||
        (info.flags & (GUI_INMENUMODE | GUI_POPUPMENUMODE | GUI_SYSTEMMENUMODE)) ||
        GetForegroundWindow() != foreground)
        return NULL;
    return info.hwndFocus;
}
static Field inspectField(HWND h) {
    Field none = {0};
    if (!h)
        return none;
    wchar_t kind[64];
    if (GetClassNameW(h, kind, ARRAYSIZE(kind)) && standardEdit(kind)) {
        DWORD_PTR mask = 1;
        if (!IsWindowEnabled(h) || !IsWindowVisible(h) ||
            (GetWindowLongPtrW(h, GWL_STYLE) & (ES_PASSWORD | ES_READONLY)) ||
            (!_wcsicmp(kind, L"Edit") && (GetWindowLongPtrW(h, GWL_STYLE) & ES_NUMBER))) {
            problem = PROTECTED_FIELD;
            return none;
        }
        if (!editMessage(h, EM_GETPASSWORDCHAR, 0, 0, &mask))
            return none;
        if (mask || !insertionPoint(h, NULL)) {
            problem = mask ? PROTECTED_FIELD : SELECTED;
            return none;
        }
        problem = NO_PROBLEM;
        return (Field){.edit = h};
    }
    // Chromium can expose the host window first, then its actual text box
    // after the accessibility tree has been populated.
    IUIAutomationElement *element = NULL;
    if (!automation || FAILED(IUIAutomation_GetFocusedElement(automation, &element)) || !element)
        return none;
    BOOL password = TRUE, focused = FALSE, enabled = FALSE;
    CONTROLTYPEID type = 0;
    if (FAILED(IUIAutomationElement_get_CurrentIsPassword(element, &password)) ||
        FAILED(IUIAutomationElement_get_CurrentHasKeyboardFocus(element, &focused)) || !focused ||
        FAILED(IUIAutomationElement_get_CurrentIsEnabled(element, &enabled)) ||
        FAILED(IUIAutomationElement_get_CurrentControlType(element, &type)))
        goto reject;
    if (password || !enabled) {
        problem = PROTECTED_FIELD;
        goto reject;
    }
    ValueState value = valueState(element);
    if (value == VALUE_READONLY) {
        problem = PROTECTED_FIELD;
        goto reject;
    }
    BOOL caret = FALSE;
    IUIAutomationTextRange *range = selection(element, &caret);
    ValueState attr = VALUE_UNKNOWN;
    if (range) {
        attr = rangeState(range);
        IUIAutomationTextRange_Release(range);
        if (!caret || attr == VALUE_READONLY) {
            problem = attr == VALUE_READONLY ? PROTECTED_FIELD : SELECTED;
            goto reject;
        }
    }
    if (type != UIA_EditControlTypeId && value != VALUE_WRITABLE && attr != VALUE_WRITABLE)
        goto reject;
    if (type != UIA_EditControlTypeId && type != UIA_DocumentControlTypeId &&
        type != UIA_ComboBoxControlTypeId && type != UIA_CustomControlTypeId &&
        type != UIA_PaneControlTypeId && type != UIA_GroupControlTypeId)
        goto reject;
    if (GetForegroundWindow() != foreground)
        goto reject;
    problem = NO_PROBLEM;
    return (Field){.uia = element, .caret = caret};
reject:
    IUIAutomationElement_Release(element);
    return none;
}
static Field editable(void) { return inspectField(focusWindow()); }

static void captureTarget(void) {
    clearTarget();
    foreground = GetForegroundWindow();
    GetWindowThreadProcessId(foreground, &targetPid);
    HWND h = focusWindow();
    // Both queues can be temporarily unavailable while the hotkey fires.
    // Retry only during capture, never attach to an arbitrary later window.
    for (int i = 0; !h && problem == BUSY && i < 2 && GetForegroundWindow() == foreground; i++) {
        Sleep(8);
        h = focusWindow();
    }
    field = inspectField(h);
    if (!hasField() && h && problem == BUSY) {
        pendingHost = h;
        acquireUntil = GetTickCount64() + 1600;
    }
}
static BOOL recoverTarget(void) {
    if (hasField() || !pendingHost)
        return hasField();
    HWND h = focusWindow();
    if (h == pendingHost && GetTickCount64() <= acquireUntil)
        field = inspectField(h);
    else if (h && h != pendingHost)
        problem = MOVED;
    if (problem != BUSY || GetTickCount64() > acquireUntil)
        pendingHost = NULL;
    return hasField();
}
static BOOL compareFields(Field a, Field b, BOOL *same) {
    if ((!a.edit && !a.uia) || (!b.edit && !b.uia))
        return FALSE;
    if (a.edit || b.edit) {
        *same = a.edit == b.edit;
        return TRUE;
    }
    if (FAILED(IUIAutomation_CompareElements(automation, a.uia, b.uia, same))) {
        problem = BUSY;
        return FALSE;
    }
    return TRUE;
}
static BOOL sameField(void) {
    Field current = editable();
    BOOL same = FALSE;
    BOOL ok = compareFields(field, current, &same) && same && (!field.caret || current.caret);
    if (!ok && problem == NO_PROBLEM)
        problem = same ? BUSY : MOVED;
    releaseField(&current);
    return ok && GetForegroundWindow() == foreground;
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
    // Keep words dictated for a previous field out of the next one, even
    // when the first editor could not display them. Preserve the whole
    // transcript on the clipboard at the end of such a session.
    if (!expected || wcscmp(typed ? typed : L"", expected))
        incomplete = TRUE;
    resetWords();
    free(boundary);
    boundary = lastTranscript ? _wcsdup(lastTranscript) : NULL;
    if (lastTranscript && !boundary)
        clearTarget();
}
static BOOL followField(void) {
    if (!hasField())
        return recoverTarget();
    Field next = editable();
    BOOL same = FALSE;
    BOOL compared = compareFields(field, next, &same);
    if (compared && !same && next.uia && !next.caret)
        problem = BUSY; // The newly focused editor has not published its caret yet.
    if (!compared || (!same && !next.edit && !next.caret)) {
        releaseField(&next);
        if (problem != BUSY)
            stopTyping(problem ? problem : MOVED);
        return FALSE;
    }
    if (same) {
        // A newly activated web editor can publish its caret after focus.
        if (next.caret)
            field.caret = TRUE;
        BOOL usable = !field.caret || next.caret;
        releaseField(&next);
        if (!usable)
            problem = BUSY;
        return usable;
    }
    releaseField(&field);
    field = next;
    switchWords();
    return hasField();
}
static BOOL modifiersHeld(void) {
    return (GetAsyncKeyState(VK_CONTROL) | GetAsyncKeyState(VK_MENU) | GetAsyncKeyState(VK_SHIFT) |
            GetAsyncKeyState(VK_LWIN) | GetAsyncKeyState(VK_RWIN)) &
           0x8000;
}
#include "uia-edit.h"
static BOOL sendText(const wchar_t *text, BOOL verifyLive) {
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
    BOOL started = FALSE;
    while (*text) {
        if (modifiersHeld() || !sameField()) {
            if (started)
                problem = REFUSED;
            else if (modifiersHeld())
                problem = BUSY;
            return FALSE;
        }
        size_t n = min(wcslen(text), 512);
        if (IS_HIGH_SURROGATE(text[n - 1]) && IS_LOW_SURROGATE(text[n]))
            n--;
        if (!unicodeBatch(text, n, NULL)) {
            problem = REFUSED;
            return FALSE;
        }
        // SendInput reports queued keys, even when beforeinput cancels the edit.
        // Never advance the transcript or resend an ambiguous keyboard batch.
        if (verifyLive && field.caret) {
            wchar_t batch[513];
            wmemcpy(batch, text, n);
            batch[n] = 0;
            if (!waitForCaret(batch, 650)) {
                if (problem != MOVED && problem != PROTECTED_FIELD)
                    problem = UNCONFIRMED;
                return FALSE;
            }
        }
        text += n;
        started = TRUE;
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
    if (n && field.caret) {
        // Field identity alone does not detect a manual edit or a moved caret.
        size_t start = n > 64 ? n - 64 : 0;
        if (IS_LOW_SURROGATE(typed[start]))
            start++;
        if (!waitForCaret(typed + start, 120)) {
            if (problem == NO_PROBLEM)
                problem = MOVED;
            return FALSE;
        }
    }
    if (!n || !wcsncmp(typed, text, n))
        return sendText(text + n, TRUE);
    if (field.uia)
        return reviseUIA(text);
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
    // Keep the unchanged prefix in place. Selecting the entire transcript
    // on every correction makes native editors jump back to its beginning.
    size_t prefix = 0;
    while (prefix < n && typed[prefix] == text[prefix])
        prefix++;
    if (prefix && IS_HIGH_SURROGATE(typed[prefix - 1]))
        prefix--;
    first += (DWORD)prefix;
    wchar_t *replacement = _wcsdup(text + prefix);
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
// Treat paragraph separators like a single space in keyboard-bound editors.
// A final formatting pass can add blank lines between already committed words.
static wchar_t *singleLine(const wchar_t *text) {
    wchar_t *out = _wcsdup(text);
    if (!out)
        return NULL;
    size_t i = 0;
    for (; *text; text++) {
        if (*text < 32) {
            if (i && out[i - 1] != L' ')
                out[i++] = L' ';
        } else {
            out[i++] = *text;
        }
    }
    out[i] = 0;
    return out;
}

static void typeDraft(wchar_t *next) {
    if (!next || !writePart(next)) {
        free(next);
        // A failed preflight has not touched the editor. Wait for the next
        // cumulative result. A partially dispatched write must never replay.
        if (problem != BUSY)
            stopTyping(problem ? problem : REFUSED);
        return;
    }
    free(typed);
    typed = next;
}
static BOOL rememberTranscript(const wchar_t *text) {
    wchar_t *copy = _wcsdup(text);
    if (!copy) {
        stopTyping(REFUSED);
        return FALSE;
    }
    free(lastTranscript);
    lastTranscript = copy;
    return TRUE;
}
// The recognizer suppresses identical partials. A short pause (even after
// a single word) must make progress without waiting for another callback.
// Follow a changed field only on a fresh ASR event, never on a timer.
static void flushPreview(void) {
    if (!previewDue || GetTickCount64() < previewDue || (field.uia && modifiersHeld()))
        return;
    previewDue = 0;
    if (!draft || !*draft || (typed && !wcscmp(typed, draft)) || (field.uia && !field.caret))
        return;
    if (sameField())
        typeDraft(_wcsdup(draft));
    if (problem == BUSY && hasField() && previewRetries-- > 0)
        previewDue = GetTickCount64() + 90;
}
static void partial(wchar_t *text) {
    previewDue = 0;
    // Take the boundary before updating the snapshot. Include words heard
    // during a transient focus failure even if we cannot display them yet.
    BOOL readyToType = followField();
    if (!hasField() || !rememberTranscript(text))
        return;
    const wchar_t *part = segment(text);
    if (!part || (!field.edit && !field.caret))
        return;
    wchar_t *line = singleLine(part);
    if (!line)
        return;
    size_t cut = 0;
    for (size_t i = 0; draft && line[i] && draft[i] == line[i]; i++)
        if (line[i] == L' ')
            cut = i;
    free(draft);
    draft = line;
    previewRetries = 3;
    previewDue = GetTickCount64() + (field.edit && readyToType ? 0 : 320);
    if (!readyToType)
        return;
    // Native controls can replace their exact range immediately. For web
    // editors show shared words first, then the whole draft during a pause.
    // Only the *changed suffix* is bounded in reviseUIA, not the utterance.
    if (field.edit) {
        flushPreview();
        return;
    }
    if (modifiersHeld() || !cut || (typed && cut <= wcslen(typed)))
        return;
    wchar_t *next = _wcsdup(line);
    if (next)
        next[cut] = 0;
    typeDraft(next);
}
static void confirmed(const wchar_t *text) {
    // A confirmed prefix can trail a recent preview. Never erase the
    // preview after it simply because a sentence was committed.
    BOOL readyToType = followField();
    if (hasField() && (!lastTranscript || wcslen(text) > wcslen(lastTranscript)) && !rememberTranscript(text))
        return;
    if (!readyToType || (!field.edit && modifiersHeld()))
        return;
    const wchar_t *part = segment(text);
    if (!part || !*part)
        return;
    wchar_t *line = singleLine(part);
    if (!line)
        return;
    size_t n = wcslen(line);
    if (draft && (n >= wcslen(draft) || wcsncmp(draft, line, n)))
        previewDue = 0;
    if (!typed || (n >= wcslen(typed) && wcscmp(typed, line)))
        typeDraft(line);
    else
        free(line);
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
    BOOL opened = OpenClipboard(owner);
    for (DWORD ms = 5; !opened && ms <= 40; ms *= 2) {
        Sleep(ms);
        opened = OpenClipboard(owner);
    }
    if (!opened) {
        GlobalFree(data);
        return FALSE;
    }
    BOOL ok = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, data) != NULL;
    CloseClipboard();
    if (!ok)
        GlobalFree(data);
    return ok;
}

// When a custom editor needs the entire result, paste one plain-text block.
// Never paste over a selection, replay after partial insertion, or send Enter.
static BOOL pasteFinal(HWND owner, const wchar_t *text) {
    if (!field.uia || typed || !*text || modifiersHeld() || !sameField())
        return FALSE;
    if (!copyText(owner, text))
        return sendText(text, FALSE);
    clipboardUsed = TRUE;
    pasteSequence = GetClipboardSequenceNumber();
    if (!sameField() || modifiersHeld() || GetClipboardOwner() != owner ||
        GetClipboardSequenceNumber() != pasteSequence || GetForegroundWindow() != foreground)
        return FALSE;
    INPUT keys[4] = {0};
    for (int i = 0; i < 4; i++) {
        keys[i].type = INPUT_KEYBOARD;
        keys[i].ki.wVk = (i == 0 || i == 3) ? VK_CONTROL : 'V';
        keys[i].ki.dwFlags = i < 2 ? 0 : KEYEVENTF_KEYUP;
    }
    UINT n = SendInput(4, keys, sizeof(INPUT));
    if (n == 2)
        SendInput(2, &keys[2], sizeof(INPUT));
    else if (n == 1 || n == 3)
        SendInput(1, &keys[3], sizeof(INPUT));
    return n == 4;
}
static BOOL deliverText(HWND owner, const wchar_t *text, DWORD chord) {
    if (field.edit)
        return writePart(text);
    wchar_t *line = singleLine(text);
    if (!line)
        return FALSE;
    BOOL ok = !typed && !boundary && chord != MAKELONG('V', MOD_CONTROL) ? pasteFinal(owner, line)
                                                                         : writePart(line);
    free(line);
    return ok;
}
