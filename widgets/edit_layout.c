#include "edit_layout.h"
#include <string.h>

size_t yu_chars(const char *text, size_t bytes) {
    size_t k = 0;
    for (size_t i = 0; i < bytes; i++)
        if (((unsigned char)text[i] & 0xc0) != 0x80) k++;
    return k;
}
int yu_width(const Yui *ui, const char *s, size_t n, YuiFont font, bool secret) {
    if (!n || !s) return 0;
    YuiMeasure measure = ui->renderer.measure;
    if (secret) {
        int width = measure ? measure(ui->renderer.host, "*", 1, font) : 8;
        return yu_clamp((int64_t)yu_chars(s, n) * yu_clamp(width, 1, 1024), 0, 16777216);
    }
    if (measure) return yu_clamp(measure(ui->renderer.host, s, n, font), 0, 16777216);
    int64_t width = 0;
    for (size_t i = 0; i < n; i++) {
        unsigned c = (unsigned char)s[i];
        if ((c & 0xc0) != 0x80) width += c < 128 ? 8 : 16;
    }
    return yu_coord(width);
}
int yu_edit_top(const YuiNode *n) {
    return n->rect.y + ((n->spec.flags & YUI_MULTILINE) ? 7 : (n->rect.h - LINE_HEIGHT) / 2);
}
bool yu_composing(const Yui *ui, const YuiNode *n) {
    return ui->focus == n->spec.id && *ui->composition && !(n->spec.flags & (YUI_READ_ONLY | YUI_SECRET));
}
int yu_span(const Yui *ui, const YuiNode *n, size_t a, size_t b) {
    return yu_width(ui, n->spec.edit->data + a, b - a, YUI_BODY, (n->spec.flags & YUI_SECRET) != 0);
}
/* While an IME owns the selection, display exactly the replacement it would
   commit. Never write provisional text into the user's buffer. */
static int caret_offset(const Yui *ui, const YuiNode *n, int *line) {
    const YuiEdit *t = n->spec.edit;
    bool preview = yu_composing(ui, n);
    size_t cursor = preview && t->anchor < t->caret ? t->anchor : t->caret;
    size_t from = 0;
    *line = 0;
    for (size_t p = 0; p < cursor; p++) {
        if (t->data[p] == '\n') {
            (*line)++;
            from = p + 1;
        }
    }
    int x = yu_span(ui, n, from, cursor);
    if (preview) {
        const char *run = ui->composition;
        for (const char *p = run; *p; p++) {
            if (*p == '\n') {
                (*line)++;
                run = p + 1;
                x = 0;
            }
        }
        x += yu_width(ui, run, strlen(run), YUI_BODY, false);
    }
    return yu_coord(x);
}
/* Nearest UTF-8 boundary in the measured line. Hit testing and drawing must
   use the same advances even if only a small part of the run is visible. */
size_t yu_byte_near(const Yui *ui, const char *s, size_t bytes, int at, bool secret) {
    if (at <= 0) return 0;
    size_t lo = 0, hi = bytes;
    while (lo < hi) {
        size_t p = lo + (hi - lo) / 2;
        while (p > lo && ((unsigned char)s[p] & 0xc0) == 0x80) p--;
        size_t next = p + 1;
        while (next < hi && ((unsigned char)s[next] & 0xc0) == 0x80) next++;
        if (yu_width(ui, s, p, YUI_BODY, secret) + yu_width(ui, s, next, YUI_BODY, secret) < 2LL * at)
            lo = next;
        else
            hi = p;
    }
    return lo;
}

void yu_edit_reveal(Yui *ui, int i) {
    YuiNode *n = &ui->nodes[i];
    YuiEdit *t = n->spec.edit;
    int line;
    int x = caret_offset(ui, n, &line);
    int width = yu_max(1, n->rect.w - 23);
    int lines = yu_max(1, (n->rect.h - 12) / LINE_HEIGHT);
    int max_pan = x, max_line = line;
    /* After deleting a long run or committing a short IME candidate the entire
       line may fit again. Never leave blank scroll space past its end. */
    if (t->pan || t->line) {
        size_t tail = yu_composing(ui, n) && t->anchor > t->caret ? t->anchor : t->caret, end = tail;
        while (end < t->length && t->data[end] != '\n') end++;
        if (t->pan) max_pan = yu_min(x, yu_max(0, x + yu_span(ui, n, tail, end) - width));
        if (t->line) {
            int below = 0;
            for (size_t p = end; p < t->length && below < lines; p++)
                if (t->data[p] == '\n') below++;
            max_line = yu_min(line, yu_max(0, line + below - lines + 1));
        }
    }
    t->pan = yu_clamp(t->pan, yu_max(0, x - width), max_pan);
    t->line = yu_clamp(t->line, yu_max(0, line - lines + 1), max_line);
}
YuiRect yui_caret_rect(const Yui *ui) {
    if (!yui_wants_text(ui)) return (YuiRect){0};
    const YuiNode *n = yui_find(ui, ui->focus);
    YuiEdit *t = n->spec.edit;
    int line;
    int x = caret_offset(ui, n, &line);
    int y = yu_coord(yu_edit_top(n) + (int64_t)(line - t->line) * LINE_HEIGHT);
    return (YuiRect){n->rect.x + 11 + x - t->pan, y + 2, 1, LINE_HEIGHT - 4};
}
size_t yu_edit_hit(const Yui *ui, const YuiNode *n, int x, int y) {
    YuiEdit *t = n->spec.edit;
    int row = yu_clamp(((int64_t)y - yu_edit_top(n)) / LINE_HEIGHT + t->line, 0, INT32_MAX);
    int at = yu_coord((int64_t)x - n->rect.x - 11 + t->pan);
    size_t start = 0;
    while (row && start < t->length)
        if (t->data[start++] == '\n') --row;
    size_t last = start;
    while (last < t->length && t->data[last] != '\n') last++;
    return start + yu_byte_near(ui, t->data + start, last - start, at, (n->spec.flags & YUI_SECRET) != 0);
}
