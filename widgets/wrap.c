#include "yui/ui.h"

static bool tail(char c) {
    return ((unsigned char)c & 0xc0) == 0x80;
}
static size_t next(const char *s, size_t n, size_t at) {
    ++at;
    while (at < n && tail(s[at])) ++at;
    return at;
}
static bool fits(const YuiRenderer *r, const char *s, size_t n, int width, YuiFont font) {
    if (r && r->measure) {
        int w = r->measure(r->host, s, n, font);
        return w >= 0 && w <= width;
    }
    for (size_t i = 0; i < n; i++) {
        if (!tail(s[i])) width -= (unsigned char)s[i] < 128 ? 8 : 16;
        if (width < 0) return false;
    }
    return true;
}
/* Probe complete runs so a measuring host can use kerning and fallback.
   Grow the probe progressively to avoid scanning the whole remaining text
   for every narrow line. Always make progress even on an oversized glyph. */
static size_t line_end(const YuiRenderer *r, const char *s, size_t length, int width, YuiFont font) {
    size_t lo = 0, hi = length;
    size_t trial = (size_t)width / 8 + 1;
    while (trial < length) {
        while (trial < length && tail(s[trial])) trial++;
        if (!fits(r, s, trial, width, font)) {
            hi = trial;
            break;
        }
        lo = trial;
        if (lo == length) return length;
        trial *= 2;
    }
    if (trial >= length && fits(r, s, length, width, font)) return length;
    while (lo < hi) {
        size_t mid = lo + (hi - lo) / 2;
        while (mid > lo && tail(s[mid])) --mid;
        if (mid == lo) mid = next(s, length, lo);
        if (mid >= hi) break;
        if (fits(r, s, mid, width, font))
            lo = mid;
        else
            hi = mid;
    }
    if (!lo) return next(s, length, 0);
    if (lo < length && (unsigned char)s[lo] < 128 && s[lo] != ' ') {
        /* Prefer a word boundary for Latin text. CJK can break between
           characters. End a long unbroken token at the last fitting glyph. */
        for (size_t i = lo; i > 0; --i) {
            char c = s[i - 1];
            if (c == ' ' || c == '\t' || c == '-' || (unsigned char)c >= 128) return i;
        }
    }
    return lo;
}
int yui_wrap(YuiParagraph *out, YuiLine *storage, size_t capacity, const char *text, size_t bytes,
             int width, int line_height, YuiFont font, const YuiRenderer *renderer) {
    if (!out) return 0;
    *out = (YuiParagraph){0};
    if (!storage || !text || bytes > INT32_MAX || width <= 0 || width > 16777216 || line_height <= 0 ||
        line_height > 16777216 || !yui_utf8(text, bytes))
        return 0;
    int count = 0;
    for (size_t at = 0;;) {
        size_t stop = at;
        while (stop < bytes && text[stop] != '\n' && text[stop] != '\r') ++stop;
        do {
            if ((size_t)count >= capacity || count >= 16777216 / line_height) return 0;
            size_t n = at == stop ? 0 : line_end(renderer, text + at, stop - at, width, font);
            storage[count++] = (YuiLine){(uint32_t)at, (uint32_t)n};
            at += n;
        } while (at < stop);
        if (at == bytes) break;
        if (text[at++] == '\r' && at < bytes && text[at] == '\n') ++at;
    }
    *out = (YuiParagraph){text, bytes, storage, count, line_height, font};
    return count * line_height;
}
