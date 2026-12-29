// Isolated Windows CI desktop only. Drive the real tray message loop and hotkeys.
// Simulate the WinMM device, preserving the capture worker and event queue.
// Short cases use fixed transcripts. The paced case uses the real recognizer.
#ifndef UNICODE
#define UNICODE
#endif
#define _UNICODE
#define COBJMACROS
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <mmsystem.h>
#include <assert.h>
#include <initguid.h>
#include <uiautomation.h>

// Inject only failures and stale UIA observations. Every successful read,
// selection and keyboard write still goes through the real Chrome provider.
static int failedReads, staleCaret;
static DWORD delayedSelection, delayedRestore;
static ULONGLONG hideSelectionUntil, staleUntil;
static DWORD delayCaret;
static BOOL hideCaret;
static HRESULT getSelection(IUIAutomationTextPattern *pattern, IUIAutomationTextRangeArray **ranges) {
    if (hideCaret) {
        *ranges = NULL;
        return E_FAIL;
    }
    return IUIAutomationTextPattern_GetSelection(pattern, ranges);
}
static HRESULT readRange(IUIAutomationTextRange *range, int limit, BSTR *text) {
    if (failedReads || GetTickCount64() < hideSelectionUntil) {
        if (failedReads)
            failedReads--;
        *text = NULL;
        return E_FAIL;
    }
    return IUIAutomationTextRange_GetText(range, limit, text);
}
static HRESULT selectRange(IUIAutomationTextRange *range) {
    HRESULT hr = IUIAutomationTextRange_Select(range);
    if (SUCCEEDED(hr) && delayedSelection) {
        hideSelectionUntil = GetTickCount64() + delayedSelection;
        delayedSelection = 0;
    } else if (SUCCEEDED(hr) && delayedRestore) {
        staleUntil = GetTickCount64() + delayedRestore;
        delayedRestore = 0;
    }
    return hr;
}
static HRESULT compareEnds(IUIAutomationTextRange *a, enum TextPatternRangeEndpoint start,
                           IUIAutomationTextRange *b, enum TextPatternRangeEndpoint end, int *value) {
    HRESULT hr = IUIAutomationTextRange_CompareEndpoints(a, start, b, end, value);
    if (SUCCEEDED(hr) && (staleCaret || GetTickCount64() < staleUntil) && !*value) {
        *value = -1;
        if (staleCaret)
            staleCaret--;
    }
    return hr;
}
static UINT sendKeys(UINT n, INPUT *keys, int size) {
    UINT sent = SendInput(n, keys, size);
    if (sent && delayCaret && (keys[0].ki.dwFlags & KEYEVENTF_UNICODE)) {
        staleUntil = GetTickCount64() + delayCaret;
        delayCaret = 0;
        staleCaret = 2;
    }
    return sent;
}
#undef IUIAutomationTextRange_GetText
#undef IUIAutomationTextPattern_GetSelection
#define IUIAutomationTextPattern_GetSelection getSelection
#undef IUIAutomationTextRange_Select
#undef IUIAutomationTextRange_CompareEndpoints
#define IUIAutomationTextRange_GetText readRange
#define IUIAutomationTextRange_Select selectRange
#define IUIAutomationTextRange_CompareEndpoints compareEnds
#define SendInput sendKeys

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
static volatile LONG queued, failQueue;
static MMRESULT fakeAdd(WAVEHDR *b) {
    if (InterlockedExchange(&failQueue, 0))
        return MMSYSERR_ERROR;
    assert(!b->dwBytesRecorded && !(b->dwFlags & WHDR_INQUEUE));
    b->dwFlags = WHDR_PREPARED | WHDR_INQUEUE;
    InterlockedIncrement(&queued);
    return MMSYSERR_NOERROR;
}
static void fakeReset(void);
#define waveInOpen(h, id, format, event, context, flags)                                                     \
    ((void)(format), assert((event) && (flags) == CALLBACK_EVENT), *(h) = (HWAVEIN)(UINT_PTR)1,              \
     MMSYSERR_NOERROR)
#define waveInPrepareHeader(...) MMSYSERR_NOERROR
#define waveInUnprepareHeader(...) ((void)0)
#define waveInAddBuffer(h, b, size) fakeAdd(b)
#define waveInStart(...) MMSYSERR_NOERROR
#define waveInReset(...) (fakeReset(), MMSYSERR_NOERROR)
#define waveInClose(...) ((void)0)
#define begin_session testBegin
#define end_session testEnd
#include "main.c"
#undef GetGUIThreadInfo
#undef SendInput

#undef begin_session
#undef end_session
static void fakeReset(void) {
    assert(!audioThread);
    for (size_t i = 0; i < ARRAYSIZE(buffers); i++)
        if (buffers[i].dwFlags & WHDR_INQUEUE)
            buffers[i].dwFlags = WHDR_PREPARED | WHDR_DONE;
}
extern void begin_session(bool, bool), end_session(void);
static const char *finalText;
static BOOL useEngine;
void testBegin(bool english, bool filtered) {
    if (useEngine)
        begin_session(english, filtered);
}
void testEnd(void) {
    if (useEngine)
        end_session();
    else
        report(1, finalText);
}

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
static BOOL readEditor(const wchar_t *expected, BOOL dispatch) {
    wchar_t text[512] = {0};
    for (int i = 0; i < 95; i++) {
        if (dispatch)
            pump(10);
        else
            Sleep(10);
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
static BOOL contains(const wchar_t *expected) { return readEditor(expected, TRUE); }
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
static BOOL clipboardMatches(const wchar_t *expected) {
    for (int i = 0; i < 10; i++) {
        if (OpenClipboard(window)) {
            HANDLE data = GetClipboardData(CF_UNICODETEXT);
            const wchar_t *text = data ? GlobalLock(data) : NULL;
            BOOL matches = text && !wcscmp(text, expected);
            if (text)
                GlobalUnlock(data);
            CloseClipboard();
            return matches;
        }
        pump(10);
    }
    return FALSE;
}
static void protectedInputs(void) {
    useEngine = FALSE;
    output = LIVE;
    toggle = TRUE;
    assert(bindKey(presets[0]));
    for (int i = 0; i < (browser ? 3 : 1); i++) {
        sequence++;
        if (browser)
            tap(TRUE, FALSE, VK_F2);
        else {
            SendMessageW(edit, WM_SETTEXT, 0, (LPARAM)L"Keep me");
            SendMessageW(edit, EM_SETSEL, 0, 4);
        }
        assert(contains(L"Keep me"));
        finalText = "Safe fallback";
        tap(TRUE, TRUE, VK_SPACE);
        pump(150);
        assert(mic);
        draftText("Safe fallback");
        draftText("Safe fallback");
        draftText("Safe fallback");
        report(3, "Safe fallback");
        pump(100);
        tap(TRUE, TRUE, VK_SPACE);
        for (int j = 0; (mic || processing) && j < 180; j++)
            pump(15);
        pump(100);
        assert(!mic && !processing);
        assert(contains(L"Keep me") && clipboardMatches(L"Safe fallback"));
    }
    printf("%s: selected text%s protected, clipboard fallback OK\n", browser ? "Chrome" : "Notepad",
           browser ? ", password and read-only input" : "");
}
static void run(int scenario) {
    reset();
    BOOL revised = scenario == 2, hold = scenario == 3 || scenario == 9;
    BOOL chord = scenario != 3;
    output = scenario == 1 ? AFTER : LIVE;
    toggle = !hold;
    assert(bindKey(scenario == 9 ? MAKELONG('J', MOD_CONTROL | MOD_ALT) : hold ? VK_F8 : presets[0]));
    WORD key = LOWORD(shortcut);
    BOOL punctuation = scenario == 6 || scenario == 10;
    const wchar_t *expected = scenario == 8 ? L"Привет"
                              : punctuation ? L"Привет, мир сегодня!"
                                            : L"Привет мир сегодня!";
    finalText = scenario == 8 ? "Привет" : punctuation ? "Привет, мир сегодня!" : "Привет мир сегодня!";
    if (scenario == 4)
        missFocus = 4;
    hideCaret = browser && revised && sequence % 3 == 1;
    keys(chord, chord, key, FALSE);
    for (int i = 0; !mic && i < 50; i++)
        pump(10);
    assert(mic && panel.window);
    if (!hasField() || sequence == 1)
        printf("Start #%d: native=%d UIA=%d caret=%d pending=%d problem=%d\n", sequence, !!field.edit,
               !!field.uia, field.caret, !!pendingHost, problem);
    if (!hold)
        keys(TRUE, TRUE, key, TRUE);
    pump(35);
    if (hideCaret) {
        assert(field.uia && !field.caret);
        hideCaret = FALSE;
    }
    const char *first = revised ? "Другой мир" : "Привет мир";
    if (scenario == 5)
        missFocus = 1;
    draftText(first);
    draftText(first);
    draftText(first);
    if (revised) {
        printf("Revision in session %d: caret=%d, preview=%d\n", sequence, field.caret, !!typed);
        assert((!browser || field.caret) && contains(browser ? L"Другой" : L"Другой мир"));
    }
    draftText("Привет мир сегодня");
    draftText("Привет мир сегодня");
    draftText("Привет мир сегодня");
    if (punctuation) {
        if (browser) {
            assert(field.uia && field.caret && typed);
            // A slightly changed commit can be shorter than the visible
            // preview. Do not remove words following that commit.
            report(3, "Привет,");
            pump(60);
            assert(contains(L"Привет мир"));
            if (scenario == 10) {
                // Late selection must be collapsed without rewriting the text.
                delayedSelection = 325;
                delayedRestore = 325;
                report(3, "Привет, мир");
                pump(50);
                assert(!delayedSelection && !delayedRestore && sameField() && contains(L"Привет мир"));
            }
            failedReads = 2;
            delayedSelection = 105;
            delayCaret = scenario == 10 ? 425 : 15;
        }
        report(3, "Привет, мир");
        report(2, "Привет, мир сегодня");
        pump(50);
        assert(!failedReads && !delayedSelection && !delayCaret && !staleCaret);
        if (browser)
            assert(hasField() && typed && !wcscmp(typed, L"Привет, мир"));
        if (!contains(browser ? L"Привет, мир" : L"Привет, мир сегодня")) {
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
    keys(chord, chord, key, TRUE);
    for (int i = 0; (mic || processing) && i < 180; i++)
        pump(15);
    assert(!missFocus);
    assert(!mic && !processing && lastResult && !wcscmp(lastResult, expected));
    if (!contains(expected)) {
        failures++;
        printf("Failed %s, scenario %d, session %d\n", browser ? "browser" : "Notepad", scenario, sequence);
    } else if (browser && output == AFTER) {
        // Wait for the DOM result above before inspecting its paste event count.
        wchar_t title[256];
        GetWindowTextW(app, title, ARRAYSIZE(title));
        BOOL once = wcsstr(title, L"-end-p1") != NULL;
        BOOL copied = clipboardMatches(expected);
        if (!once || !copied) {
            printf("Paste check: one event=%d, clipboard=%d\n", once, copied);
            failures++;
        }
    }
}
// The web page focuses another field on the final input event. No retry
// may send a duplicate into that field.
static void moveAfterCorrection(void) {
    useEngine = FALSE;
    output = LIVE;
    toggle = TRUE;
    assert(bindKey(presets[0]));
    reset();
    finalText = "Next!";
    tap(TRUE, TRUE, VK_SPACE);
    pump(100);
    assert(mic && hasField());
    for (int i = 0; i < 3; i++)
        draftText("Earlier draft");
    assert(contains(L"Earlier"));
    tap(TRUE, TRUE, VK_SPACE);
    for (int i = 0; (mic || processing) && i < 180; i++)
        pump(15);
    assert(!mic && !processing && lastResult && !wcscmp(lastResult, L"Next!"));
    sequence++;
    assert(contains(L""));
    pump(300);
    assert(contains(L""));
    puts("Chrome: focus moved immediately after replacement, new field untouched");
}

static void refusedCorrection(void) {
    useEngine = FALSE;
    output = LIVE;
    toggle = TRUE;
    assert(bindKey(presets[0]));
    reset();
    finalText = "Blocked replacement";
    tap(TRUE, TRUE, VK_SPACE);
    pump(100);
    assert(mic && hasField());
    for (int i = 0; i < 3; i++)
        draftText("Unchanged draft");
    assert(contains(L"Unchanged"));
    tap(TRUE, TRUE, VK_SPACE);
    for (int i = 0; (mic || processing) && i < 180; i++)
        pump(15);
    assert(!mic && !processing && contains(L"Unchanged") && clipboardMatches(L"Blocked replacement"));
    assert(wcsstr(tray.szTip, L"Check selection"));
    pump(200);
    assert(contains(L"Unchanged"));
    puts("Chrome: page canceled beforeinput, no replay, check-selection warning and full transcript copied");
}

// A page can consume an append without reporting an error to SendInput.
// Moving the caret by hand must also stop the stream before the next write.
static void interruptedAppend(BOOL move) {
    useEngine = FALSE;
    output = LIVE;
    toggle = TRUE;
    assert(bindKey(presets[0]));
    reset();
    finalText = move ? "Hello there" : "Unchanged suffix";
    tap(TRUE, TRUE, VK_SPACE);
    pump(100);
    assert(mic && hasField());
    const wchar_t *prefix = move ? L"Hello" : L"Unchanged";
    draftText(move ? "Hello" : "Unchanged");
    assert(contains(prefix));
    if (move) {
        tap(FALSE, FALSE, VK_LEFT);
        pump(90);
    }
    draftText(finalText);
    for (int i = 0; hasField() && i < 80; i++)
        pump(20);
    assert(mic && !hasField() && contains(prefix));
    tap(TRUE, TRUE, VK_SPACE);
    for (int i = 0; (mic || processing) && i < 180; i++)
        pump(15);
    assert(!mic && !processing && contains(prefix));
    assert(clipboardMatches(move ? L"Hello there" : L"Unchanged suffix"));
    puts(move ? "Manual caret move: no edit at new position" : "Canceled append: no replay, full text copied");
}

static void switchUnconfirmed(void) {
    useEngine = FALSE;
    output = LIVE;
    toggle = TRUE;
    assert(bindKey(presets[0]));
    reset();
    hideCaret = TRUE;
    finalText = "Private words hidden Public words";
    tap(TRUE, TRUE, VK_SPACE);
    pump(100);
    assert(mic && field.uia && !field.caret);
    for (int i = 0; i < 3; i++)
        draftText("Private words");
    assert(!typed && lastTranscript && contains(L""));
    missFocus = 2;
    draftText("Private words hidden");
    assert(!missFocus && hasField() && !typed && lastTranscript &&
           !wcscmp(lastTranscript, L"Private words hidden"));
    hideCaret = FALSE;
    reset();
    for (int i = 0; i < 3; i++)
        draftText(finalText);
    assert(incomplete && contains(L"Public"));
    tap(TRUE, TRUE, VK_SPACE);
    for (int i = 0; (mic || processing) && i < 180; i++)
        pump(15);
    assert(!mic && !processing && contains(L"Public words"));
    assert(clipboardMatches(L"Private words hidden Public words"));
    puts("Chrome: draft stayed out of the next field, full transcript copied");
}

// One device event may cover multiple buffers. Deliberately do not run the
// main message loop here: a busy editor must not block capture or requeueing.
static void deliverBuffers(size_t first, size_t count) {
    assert(count && count <= ARRAYSIZE(buffers) && mic && audioThread);
    LONG target = InterlockedCompareExchange(&queued, 0, 0) + (LONG)count;
    for (size_t i = 0; i < count; i++) {
        WAVEHDR *b = &buffers[(first + i) % ARRAYSIZE(buffers)];
        assert(b->dwFlags & WHDR_INQUEUE);
        b->dwFlags = WHDR_PREPARED | WHDR_DONE;
    }
    assert(SetEvent(audioReady));
    ULONGLONG deadline = GetTickCount64() + 5000;
    while (InterlockedCompareExchange(&queued, 0, 0) < target) {
        assert(GetTickCount64() < deadline);
        SwitchToThread();
    }
}
static void captureUnderLoad(void) {
    useEngine = FALSE;
    output = COPY;
    toggle = TRUE;
    finalText = "Audio test";
    assert(bindKey(presets[0]));
    tap(TRUE, TRUE, VK_SPACE);
    pump(80);
    assert(mic && audioThread);
    for (int batch = 0; batch < 4; batch++) {
        for (size_t i = 0; i < ARRAYSIZE(buffers); i++)
            buffers[i].dwBytesRecorded = buffers[i].dwBufferLength;
        deliverBuffers(0, ARRAYSIZE(buffers));
    }
    // The device returns this incomplete buffer on reset, without a prior event.
    pcm[0][0] = 12345;
    buffers[0].dwBytesRecorded = 34;
    tap(TRUE, TRUE, VK_SPACE);
    pump(120);
    assert(!mic && !processing && !audioThread && !audioReady && !audioStop);
    assert(framesReceived == 4 * ARRAYSIZE(buffers) * ARRAYSIZE(pcm[0]) + 17 && peak == 12345);
    output = AFTER;
    for (int hotkeyFirst = 0; hotkeyFirst < 2; hotkeyFirst++) {
        finalText = hotkeyFirst ? "Partial before stop" : "Partial before error";
        tap(TRUE, TRUE, VK_SPACE);
        pump(80);
        assert(mic && audioThread && hasField());
        InterlockedExchange(&failQueue, 1);
        buffers[0].dwBytesRecorded = 2;
        buffers[0].dwFlags = WHDR_PREPARED | WHDR_DONE;
        assert(SetEvent(audioReady));
        if (hotkeyFirst) {
            assert(WaitForSingleObject(audioThread, 5000) == WAIT_OBJECT_0);
            SendMessageW(window, WM_HOTKEY, activeId, 0);
        }
        for (int i = 0; (mic || processing) && i < 80; i++)
            pump(15);
        assert(!mic && !processing && !audioThread && !audioReady && !audioStop && !discard && !failQueue);
        assert(clipboardMatches(hotkeyFirst ? L"Partial before stop" : L"Partial before error"));
        assert(wcsstr(tray.szTip, L"Microphone stopped") && contains(L"Привет, мир сегодня!"));
    }
    puts("Capture worker: 128 buffers without UI dispatch, partial tail and device failure cleanup OK");
}

// Production suppresses duplicate drafts. Read back the editor during each
// pause, including a same-length revision and a shorter correction.
static void conversation(void) {
    useEngine = FALSE;
    output = LIVE;
    toggle = TRUE;
    assert(bindKey(presets[0]));
    reset();
    finalText = "Привет, Анна! Как дела?";
    tap(TRUE, TRUE, VK_SPACE);
    pump(100);
    assert(mic && hasField());
    report(2, "При");
    report(2, "Приве");
    draftText("Привет");
    if (browser)
        missFocus = 2; // The first timer tick must retry a transient focus failure.
    assert(contains(L"Привет") && mic && !missFocus);
    draftText("Привет Ан");
    draftText("Привет, Инна");
    assert(contains(L"Привет, Инна") && mic);
    draftText("Привет, Анна");
    assert(contains(L"Привет, Анна") && mic);
    draftText("Привет, Анна!\n\nКак вы там");
    assert(contains(L"Привет, Анна! Как вы там") && mic);
    draftText("Привет, Анна! Как дела");
    assert(contains(L"Привет, Анна! Как дела") && mic);
    tap(TRUE, TRUE, VK_SPACE);
    for (int i = 0; (mic || processing) && i < 180; i++)
        pump(15);
    assert(!mic && !processing && contains(L"Привет, Анна! Как дела?"));
    puts("Conversation: five visible checkpoints including one word, revised name and shortened phrase");
}

// A name near the start of one uninterrupted phrase can change late.
// Exercise a correction larger than 256 units without a long audio fixture.
static void reviseFirstWord(void) {
    useEngine = FALSE;
    output = LIVE;
    toggle = TRUE;
    assert(bindKey(presets[0]));
    reset();
    tap(TRUE, TRUE, VK_SPACE);
    pump(100);
    assert(mic && field.caret);
    char phrase[340] = "Anna";
    for (int i = 0; i < 10; i++)
        strcat(phrase, " will join the meeting tomorrow");
    wchar_t expected[340];
    assert(MultiByteToWideChar(CP_UTF8, 0, phrase, -1, expected, ARRAYSIZE(expected)));
    draftText(phrase);
    assert(contains(expected) && mic);
    memcpy(phrase, "Emma", 4);
    wmemcpy(expected, L"Emma", 4);
    draftText(phrase);
    assert(contains(expected) && mic && hasField());
    finalText = phrase;
    tap(TRUE, TRUE, VK_SPACE);
    for (int i = 0; (mic || processing) && i < 180; i++)
        pump(15);
    assert(!mic && !processing && contains(expected));
    finalText = NULL;
    printf("Chrome: %zu-character name correction before stop OK\n", wcslen(expected));
}

// Feed a known 16 kHz PCM stream to the production engine. The UI stays
// responsive and must have typed live text before we request the final result.
static void realSpeech(void) {
    ready = FALSE;
    initialize("target\\portable\\PepeKey\\models", report);
    for (int i = 0; !ready && i < 500; i++)
        pump(20);
    assert(ready);
    useEngine = TRUE;
    reset();
    output = LIVE;
    toggle = TRUE;
    en = focus = TRUE;
    assert(bindKey(presets[0]));
    tap(TRUE, TRUE, VK_SPACE);
    for (int i = 0; !mic && i < 50; i++)
        pump(10);
    assert(mic);
    FILE *f = fopen("target/fixture.pcm", "rb");
    assert(f);
    ULONGLONG bytes = 0, startTime = GetTickCount64();
    FILE *marker = fopen("target/last-phrase.txt", "r");
    unsigned int lastPhrase;
    assert(marker && fscanf(marker, "%u", &lastPhrase) == 1 && lastPhrase > 64000);
    fclose(marker);
    size_t index = 0, progress = 0, resumed = 0;
    wchar_t *visible = NULL;
    BOOL early = FALSE;
    for (;;) {
        WAVEHDR *b = &buffers[index];
        b->dwBytesRecorded = (DWORD)fread(b->lpData, 1, b->dwBufferLength, f);
        if (!b->dwBytesRecorded)
            break;
        bytes += b->dwBytesRecorded;
        // Match a 16 kHz microphone: one 640-sample packet every 40 ms.
        ULONGLONG due = startTime + bytes / 32, now = GetTickCount64();
        pump(due > now ? (DWORD)(due - now) : 0);
        deliverBuffers(index, 1);
        index = (index + 1) % ARRAYSIZE(buffers);
        assert(mic && (hasField() || pendingHost));
        if (typed && (!visible || wcscmp(typed, visible))) {
            assert(readEditor(typed, FALSE));
            free(visible);
            visible = _wcsdup(typed);
            assert(visible);
            progress++;
            printf("Live input at %llu ms: %zu visible characters\n", bytes / 32, wcslen(visible));
            if (bytes < 32000 * 6)
                early = TRUE;
            // The final word may be corrected at stop. Measure visible
            // changes after the actual pause, then verify the final word.
            if (bytes > lastPhrase)
                resumed++;
        }
    }
    assert(feof(f) && framesReceived * 2 == bytes);
    fclose(f);
    free(visible);
    assert(early && resumed >= 2 && progress >= 4);
    tap(TRUE, TRUE, VK_SPACE);
    for (int i = 0; i < 1000 && (mic || processing || !lastResult); i++)
        pump(20);
    assert(!mic && !processing && lastResult);
    assert(wcsstr(lastResult, L"apple") || wcsstr(lastResult, L"Apple"));
    wchar_t *expected = browser ? singleLine(lastResult) : _wcsdup(lastResult);
    assert(expected);
    if (!browser)
        for (wchar_t *c = expected; *c; c++)
            if (*c < 32)
                *c = L' ';
    size_t size = wcslen(expected) + 2;
    BOOL matches = FALSE;
    for (int attempt = 0; !matches && attempt < 30; attempt++) {
        pump(30);
        if (browser) {
            IUIAutomationElement *e = NULL;
            IUIAutomationValuePattern *value = NULL;
            BSTR actual = NULL;
            matches = SUCCEEDED(IUIAutomation_GetFocusedElement(automation, &e)) && e &&
                      SUCCEEDED(IUIAutomationElement_GetCurrentPatternAs(
                          e, UIA_ValuePatternId, &IID_IUIAutomationValuePattern, (void **)&value)) &&
                      value && SUCCEEDED(IUIAutomationValuePattern_get_CurrentValue(value, &actual)) &&
                      actual && !wcscmp(actual, expected);
            SysFreeString(actual);
            if (value)
                IUIAutomationValuePattern_Release(value);
            if (e)
                IUIAutomationElement_Release(e);
        } else {
            wchar_t *actual = calloc(size, sizeof(wchar_t));
            assert(actual);
            SendMessageW(edit, WM_GETTEXT, size, (LPARAM)actual);
            matches = !wcscmp(actual, expected);
            free(actual);
        }
    }
    assert(matches);
    printf("Paced speech -> %s: %zu characters, final marker, exact field match\n",
           browser ? "Chrome" : "Notepad", wcslen(expected));
    free(expected);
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
    // A fresh Chrome profile can take more than ten seconds on a cold CI desktop.
    for (int n = 0; !app && n < 900; n++) {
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
    for (int i = 0; i < 11; i++)
        for (int j = 0; j < (browser ? 3 : 4); j++)
            run(i);
    printf("%s: %d / %d exact matches\n", argv[2], sequence - failures, sequence);
    captureUnderLoad();
    for (int i = 0; i < (browser ? 3 : 1); i++)
        conversation();
    realSpeech();
    if (browser) {
        moveAfterCorrection();
        refusedCorrection();
        switchUnconfirmed();
        reviseFirstWord();
        interruptedAppend(FALSE);
        interruptedAppend(TRUE);
    }
    protectedInputs();
    DestroyWindow(window);
    IUIAutomation_Release(automation);
    CoUninitialize();
    return failures != 0;
}
