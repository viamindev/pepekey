#pragma once
#include <stddef.h>
#include <stdint.h>

// Both platforms index text in UTF-16. The recognizer resends the whole
// utterance, sometimes revising case, whitespace and sentence punctuation.
static uint16_t fieldFold(uint16_t c) {
    if (c == 0x401 || c == 0x451) return 0x435; // ё/е
    if ((c >= 'A' && c <= 'Z') || (c >= 0x410 && c <= 0x42f)) return c + 32;
    return c;
}
static int fieldSeparator(uint16_t c) {
    return c <= ' ' || c == ',' || c == '.' || c == '!' || c == '?' ||
           c == ':' || c == ';' || c == 0x2026 || c == 0xa0 ||
           c == '"' || c == 0xab || c == 0xbb || c == 0x2013 || c == 0x2014 ||
           c == 0x201c || c == 0x201d || c == 0x201e;
}
// Never guess how many words to skip after a lexical rewrite. The caller
// can wait for a later draft or fall back to the full transcript on failure.
static size_t fieldOffset(const uint16_t *old, size_t n, const uint16_t *text, size_t len) {
    if (!n) return 0;
    size_t i = 0, j = 0;
    for (;;) {
        while (i < n && fieldSeparator(old[i])) i++;
        // An opening quote after the boundary belongs to the new field.
        // Consume closing quotes attached to the preceding word as usual.
        int gap = 0;
        size_t quote = SIZE_MAX;
        while (j < len && fieldSeparator(text[j])) {
            uint16_t c = text[j];
            if (i == n && gap && quote == SIZE_MAX &&
                (c == '"' || c == 0xab || c == 0x201c || c == 0x201e))
                quote = j;
            if (c <= ' ' || c == 0xa0 || c == 0x2013 || c == 0x2014) gap = 1;
            j++;
        }
        if (i == n) return j < len && quote != SIZE_MAX ? quote : j;
        while (i < n && !fieldSeparator(old[i])) {
            if (j == len || fieldFold(old[i]) != fieldFold(text[j])) return SIZE_MAX;
            i++; j++;
        }
        if (j < len && !fieldSeparator(text[j])) return SIZE_MAX;
    }
}
