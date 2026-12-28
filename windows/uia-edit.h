// Some web editors expose the caret and support selecting a known text range.
// Keep speculative edits local to that range. Other editors get frozen speech.
static BOOL unicodeBatch(const wchar_t *s, size_t count, BOOL *dispatched) {
    if (dispatched)
        *dispatched = FALSE;
    if (!count || count > 512 || modifiersHeld() || GetForegroundWindow() != foreground)
        return FALSE;
    INPUT *keys = calloc(count * 2, sizeof(INPUT));
    if (!keys)
        return FALSE;
    for (size_t i = 0; i < count; i++) {
        INPUT *k = &keys[2 * i];
        k->type = INPUT_KEYBOARD;
        k->ki.wScan = s[i] < 32 ? L' ' : s[i];
        k->ki.dwFlags = KEYEVENTF_UNICODE;
        k[1] = k[0];
        k[1].ki.dwFlags |= KEYEVENTF_KEYUP;
    }
    UINT n = SendInput((UINT)(count * 2), keys, sizeof(INPUT));
    if (dispatched)
        *dispatched = n != 0;
    if (n % 2)
        SendInput(1, &keys[n], sizeof(INPUT));
    free(keys);
    return n == count * 2;
}

static BOOL matchesText(IUIAutomationTextRange *range, const wchar_t *expected) {
    BSTR text = NULL;
    size_t n = wcslen(expected);
    BOOL ok = SUCCEEDED(IUIAutomationTextRange_GetText(range, (int)n + 1, &text)) && text &&
              SysStringLen(text) == n;
    for (size_t i = 0; ok && i < n; i++)
        ok = text[i] == expected[i] || (text[i] == 0xa0 && expected[i] == L' ');
    SysFreeString(text);
    return ok;
}

// Verify the exact span selected by this operation. A normal sameField()
// check rejects nonempty selections, including ones we just made ourselves.
static BOOL selectedOwnText(IUIAutomationTextRange *wanted, const wchar_t *expected) {
    IUIAutomationElement *now = NULL;
    BOOL same = FALSE, focused = FALSE, password = TRUE, enabled = FALSE;
    BOOL ok = GetForegroundWindow() == foreground &&
              SUCCEEDED(IUIAutomation_GetFocusedElement(automation, &now)) && now &&
              SUCCEEDED(IUIAutomation_CompareElements(automation, field.uia, now, &same)) && same &&
              SUCCEEDED(IUIAutomationElement_get_CurrentHasKeyboardFocus(now, &focused)) && focused &&
              SUCCEEDED(IUIAutomationElement_get_CurrentIsEnabled(now, &enabled)) && enabled &&
              SUCCEEDED(IUIAutomationElement_get_CurrentIsPassword(now, &password)) && !password;
    if (ok) {
        BOOL empty;
        IUIAutomationTextRange *current = selection(now, &empty);
        BOOL equal = FALSE;
        ok = current && !empty && SUCCEEDED(IUIAutomationTextRange_Compare(wanted, current, &equal)) &&
             equal && matchesText(current, expected);
        if (current)
            IUIAutomationTextRange_Release(current);
    }
    if (now)
        IUIAutomationElement_Release(now);
    return ok && GetForegroundWindow() == foreground;
}

static BOOL waitForSelection(IUIAutomationTextRange *range, const wchar_t *old, DWORD timeout) {
    ULONGLONG until = GetTickCount64() + timeout;
    for (;;) {
        if (selectedOwnText(range, old))
            return TRUE;
        if (GetForegroundWindow() != foreground || GetTickCount64() >= until)
            return FALSE;
        Sleep(8);
    }
}

static BOOL beforeCaret(IUIAutomationTextRange *range, const wchar_t *expected) {
    int moved = 0, count = (int)wcslen(expected);
    return SUCCEEDED(IUIAutomationTextRange_MoveEndpointByUnit(range, TextPatternRangeEndpoint_Start,
                                                               TextUnit_Character, -count, &moved)) &&
           moved == -count && matchesText(range, expected);
}

// SendInput only queues events. A page may cancel beforeinput or publish a
// stale selection. Confirm the new text in the same editor without replaying it.
static BOOL waitForCaret(const wchar_t *expected, DWORD timeout) {
    ULONGLONG until = GetTickCount64() + timeout;
    for (;;) {
        if (sameField()) {
            if (!expected)
                return TRUE;
            BOOL empty;
            IUIAutomationTextRange *range = selection(field.uia, &empty);
            BOOL matches = range && empty && beforeCaret(range, expected);
            if (range)
                IUIAutomationTextRange_Release(range);
            if (matches)
                return TRUE;
        }
        if (problem == MOVED || problem == PROTECTED_FIELD || GetTickCount64() >= until)
            return FALSE;
        Sleep(8);
    }
}

static BOOL reviseUIA(const wchar_t *next) {
    if (!field.caret || modifiersHeld() || !sameField())
        return FALSE;
    size_t prefix = 0;
    while (typed[prefix] && typed[prefix] == next[prefix])
        prefix++;
    // A shortened final can replace the last common character plus the
    // obsolete suffix with that character. This needs no synthetic Delete.
    if (!next[prefix] && prefix)
        prefix--;
    if (prefix && IS_HIGH_SURROGATE(typed[prefix - 1]))
        prefix--;
    const wchar_t *old = typed + prefix, *replacement = next + prefix;
    size_t n = wcslen(old), count = wcslen(replacement);
    // Never use blind Delete/Backspace. Bound the text we will select and
    // send the entire replacement as a single keyboard operation.
    if (!n || n > 256 || !count || count > 512)
        return FALSE;
    // A provider can still be publishing the previous keyboard batch. Re-read
    // a fresh range before selection. No text has been dispatched at this point.
    for (int i = 0; i < 4; i++) {
        if (i) {
            Sleep(8);
            if (!sameField())
                return FALSE;
        }
        BOOL empty;
        IUIAutomationTextRange *caret = selection(field.uia, &empty), *range = NULL;
        BOOL matches = caret && empty && SUCCEEDED(IUIAutomationTextRange_Clone(caret, &range)) && range &&
                       beforeCaret(range, old);
        BOOL ok = FALSE;
        if (matches && sameField() && !modifiersHeld() && SUCCEEDED(IUIAutomationTextRange_Select(range))) {
            BOOL selected = waitForSelection(range, old, 220);
            if (selected && !modifiersHeld()) {
                BOOL dispatched;
                ok = unicodeBatch(replacement, count, &dispatched) && waitForCaret(replacement, 800);
                if (!ok) {
                    // A timeout cannot cancel queued keyboard input. Moving the
                    // caret now could turn a delayed replacement into an append.
                    if (!dispatched) {
                        if (selectedOwnText(range, old) && SUCCEEDED(IUIAutomationTextRange_Select(caret)))
                            waitForCaret(NULL, 650);
                        problem = REFUSED;
                    } else if (problem != MOVED && problem != PROTECTED_FIELD) {
                        problem = UNCONFIRMED;
                    }
                }
            } else {
                // Select may complete late. Undo only our exact verified span,
                // and never send a delayed replacement after the deadline.
                if (waitForSelection(range, old, 280) && SUCCEEDED(IUIAutomationTextRange_Select(caret)))
                    waitForCaret(NULL, 650);
                problem = BUSY;
            }
        } else if (problem == NO_PROBLEM) {
            problem = BUSY;
        }
        if (range)
            IUIAutomationTextRange_Release(range);
        if (caret)
            IUIAutomationTextRange_Release(caret);
        if (matches)
            return ok;
    }
    return FALSE;
}
