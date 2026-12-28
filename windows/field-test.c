// Exercise field changes without UI Automation, keyboard input or clipboard access.
#define UNICODE
#define COBJMACROS
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <wchar.h>
#include <assert.h>
#include "input.h"

int main(void) {
    // All updates were deferred by Ctrl + Alt. Keep a full copy on final.
    lastTranscript = _wcsdup(L"First field");
    switchWords();
    assert(incomplete && !wcscmp(segment(L"First field, second."), L"second."));
    clearTarget();
    assert(!incomplete && !boundary);

    // All words reached A, then B. Ignore case and punctuation on return to A.
    lastTranscript = _wcsdup(L"Один");
    typed = _wcsdup(L"Один");
    switchWords();
    assert(!incomplete);
    free(lastTranscript);
    lastTranscript = _wcsdup(L"один, два");
    typed = _wcsdup(L"два");
    switchWords();
    assert(!incomplete && !wcscmp(segment(L"Один два три"), L"три"));
    assert(!segment(L"Один другой три"));
    clearTarget();

    lastTranscript = _wcsdup(L"Partially typed");
    typed = _wcsdup(L"Partially");
    switchWords();
    assert(incomplete);
    clearTarget();
    return 0;
}
