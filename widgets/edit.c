#include "yui/edit.h"
#include <string.h>

static bool cont(unsigned char b) {
    return (b & 0xc0) == 0x80;
}
bool yui_utf8(const char *text, size_t bytes) {
    if (!text) return !bytes;
    const unsigned char *s = (const unsigned char *)text;
    for (size_t i = 0; i < bytes;) {
        unsigned b = s[i++];
        if (!b) return false;
        if (b < 128) continue;
        if (b < 0xc2 || b > 0xf4) return false;
        size_t n = b < 0xe0 ? 1 : b < 0xf0 ? 2 : 3;
        if (bytes - i < n || (b == 0xe0 && s[i] < 0xa0) || (b == 0xed && s[i] >= 0xa0) ||
            (b == 0xf0 && s[i] < 0x90) || (b == 0xf4 && s[i] >= 0x90))
            return false;
        while (n--)
            if (!cont(s[i++])) return false;
    }
    return true;
}
bool yui_edit_init(YuiEdit *e, char *buf, size_t cap) {
    if (!e || !buf || !cap || cap > INT32_MAX) return false;
    const char *end = memchr(buf, 0, cap);
    if (!end || !yui_utf8(buf, (size_t)(end - buf))) return false;
    size_t n = (size_t)(end - buf);
    *e = (YuiEdit){buf, cap, n, n, n, 0, 0, 1};
    return true;
}
static bool valid(const YuiEdit *e) {
    return e && e->data && e->length < e->capacity && e->anchor <= e->length && e->caret <= e->length;
}
static size_t start_at(const YuiEdit *e, size_t p) {
    if (p >= e->length) return e->length;
    while (p && cont((unsigned char)e->data[p])) --p;
    return p;
}
static size_t left(const YuiEdit *e, size_t at) {
    return at ? start_at(e, at - 1) : 0;
}
static size_t right(const YuiEdit *e, size_t at) {
    if (at >= e->length) return e->length;
    while (++at < e->length && cont((unsigned char)e->data[at])) {
    }
    return at;
}
void yui_edit_selection(YuiEdit *e, size_t anchor, size_t caret) {
    if (!valid(e)) return;
    e->anchor = start_at(e, anchor);
    e->caret = start_at(e, caret);
}
static void range(const YuiEdit *e, size_t *lo, size_t *hi) {
    *lo = e->anchor < e->caret ? e->anchor : e->caret;
    *hi = e->anchor > e->caret ? e->anchor : e->caret;
}
size_t yui_edit_copy(const YuiEdit *e, char *dest, size_t cap, unsigned flags) {
    if (dest && cap) dest[0] = 0;
    if (!valid(e) || (flags & YUI_SECRET)) return 0;
    size_t a, b;
    range(e, &a, &b);
    if (dest && cap > b - a) {
        memcpy(dest, e->data + a, b - a);
        dest[b - a] = 0;
    }
    return b - a;
}
static bool replace(YuiEdit *e, size_t a, size_t b, const char *text, size_t n, unsigned flags) {
    if (flags & (YUI_INACTIVE | YUI_READ_ONLY | YUI_HIDDEN)) return false;
    if (n >= e->capacity - (e->length - (b - a)) || !yui_utf8(text, n)) return false;
    for (size_t i = 0; i < n; i++)
        if ((unsigned char)text[i] < 32 &&
            (!(flags & YUI_MULTILINE) || (text[i] != '\n' && text[i] != '\t')))
            return false;
    /* Never invalidate a caller's own source range halfway through replacement. */
    uintptr_t src = (uintptr_t)text, dst = (uintptr_t)e->data;
    if (n && (src >= dst ? src - dst < e->capacity : dst - src < n)) return false;
    if (a == b && !n) return false;
    size_t old = e->length;
    memmove(e->data + a + n, e->data + b, old - b + 1);
    if (n) memcpy(e->data + a, text, n);
    e->anchor = e->caret = a + n;
    e->length = old - (b - a) + n;
    if ((flags & YUI_SECRET) && e->length < old) memset(e->data + e->length + 1, 0, old - e->length);
    if (!++e->version) ++e->version;
    return true;
}
bool yui_edit_text(YuiEdit *e, const char *s, size_t n, unsigned flags) {
    if (!valid(e)) return false;
    size_t a, b;
    range(e, &a, &b);
    return replace(e, a, b, s, n, flags);
}
static bool space(char c) {
    return c == ' ' || c == '\n' || c == '\t';
}
static size_t jump(const YuiEdit *e, size_t at, bool back, bool word) {
    if (!word) return back ? left(e, at) : right(e, at);
    if (back) {
        while (at && space(e->data[left(e, at)])) at = left(e, at);
        while (at && !space(e->data[left(e, at)])) at = left(e, at);
    } else {
        while (at < e->length && !space(e->data[at])) at = right(e, at);
        while (at < e->length && space(e->data[at])) at = right(e, at);
    }
    return at;
}
static size_t line_edge(const YuiEdit *e, size_t i, bool start) {
    if (start)
        while (i && e->data[i - 1] != '\n') i--;
    else
        while (i < e->length && e->data[i] != '\n') i++;
    return i;
}
static size_t vertical(const YuiEdit *e, size_t i, bool up) {
    size_t start = line_edge(e, i, true), n = 0;
    for (size_t k = start; k < i; k = right(e, k)) n++;
    if (up)
        start = start ? line_edge(e, start - 1, true) : 0;
    else {
        start = line_edge(e, i, false);
        if (start < e->length) start++;
    }
    while (n && start < e->length && e->data[start] != '\n') {
        start = right(e, start);
        n--;
    }
    return start;
}
bool yui_edit_key(YuiEdit *e, YuiKey key, unsigned mod, unsigned flags) {
    if (!valid(e) || mod & (YUI_COMPOSING | YUI_ALT) || flags & (YUI_HIDDEN | YUI_INACTIVE)) return false;
    bool ctrl = (mod & YUI_CONTROL) != 0, shift = (mod & YUI_SHIFT) != 0;
    size_t a, b;
    range(e, &a, &b);
    size_t pos = e->caret;
    switch (key) {
    case YUI_KEY_A:
        if (!ctrl) return false;
        e->anchor = 0;
        e->caret = e->length;
        return true;
    case YUI_KEY_LEFT:
        pos = !shift && a != b ? a : jump(e, pos, true, ctrl);
        break;
    case YUI_KEY_RIGHT:
        pos = !shift && a != b ? b : jump(e, pos, false, ctrl);
        break;
    case YUI_KEY_UP:
    case YUI_KEY_DOWN:
        if (!(flags & YUI_MULTILINE)) return false;
        pos = vertical(e, pos, key == YUI_KEY_UP);
        break;
    case YUI_KEY_HOME:
        pos = ctrl ? 0 : line_edge(e, pos, true);
        break;
    case YUI_KEY_END:
        pos = ctrl ? e->length : line_edge(e, pos, false);
        break;
    case YUI_KEY_BACKSPACE:
    case YUI_KEY_DELETE:
        if (a == b) {
            if (key == YUI_KEY_BACKSPACE)
                a = jump(e, pos, true, ctrl);
            else
                b = jump(e, pos, false, ctrl);
        }
        return replace(e, a, b, NULL, 0, flags);
    default:
        return false;
    }
    if (!shift) e->anchor = pos;
    e->caret = pos;
    return true;
}
