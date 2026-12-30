#include "edit_layout.h"
#include <string.h>

typedef struct {
    const Yui *ui;
    const YuiNode *node;
    YuiRect clip;
    const YuiTheme *theme;
} Brush;
static void emit(Brush *b, YuiDraw op) {
    if (!b->ui->renderer.paint) return;
    YuiRect clip = yui_clip(op.box, b->clip);
    if (!clip.w || !clip.h) return;
    op.clip = clip;
    op.owner = b->node->spec.id;
    b->ui->renderer.paint(b->ui->renderer.host, &op);
}
static void fill(Brush *b, YuiRect r, unsigned color, int radius, unsigned border, int stroke) {
    emit(b, (YuiDraw){.shape = YUI_BOX,
                      .box = r,
                      .color = color,
                      .radius = radius,
                      .border = border,
                      .stroke = stroke});
}
static void elevation(Brush b, YuiRect r, int radius, bool modal) {
    if (!(b.ui->renderer.capabilities & YUI_RENDER_ALPHA)) return;
    b.clip = b.node->parent < 0 || modal || b.node->spec.kind == YUI_CHOICE
                 ? b.ui->viewport
                 : b.ui->nodes[b.node->parent].clip;
    if (modal)
        emit(&b, (YuiDraw){.shape = YUI_BOX,
                           .box = b.ui->viewport,
                           .color = b.theme->overlay,
                           .flags = YUI_DRAW_ALPHA,
                           .opacity = 61});
    /* Progressively round the penumbra. Both hosts and mesh consumers get
       ordinary clipped boxes. Painting never creates extra hit targets. */
    for (int i = 6; i >= 1; i--) {
        int d = i * 2;
        emit(&b, (YuiDraw){.shape = YUI_BOX,
                           .box = {r.x - d, r.y + 4 - d, r.w + 2 * d, r.h + 2 * d},
                           .radius = radius + d,
                           .color = b.theme->shadow,
                           .flags = YUI_DRAW_ALPHA,
                           .opacity = (uint8_t)(12 - i * 3 / 2)});
    }
}
static void slice(Brush *b, YuiRect r, const char *s, size_t count, YuiFont font, unsigned color,
                  YuiAlign align, unsigned flags) {
    if (!s || !count || count > INT32_MAX) return;
    emit(b, (YuiDraw){.shape = YUI_TEXT,
                      .box = r,
                      .color = color,
                      .text = s,
                      .font = font,
                      .align = align,
                      .text_bytes = (uint32_t)count,
                      .flags = flags});
}
static void label(Brush *b, YuiRect r, const char *s, YuiFont font, unsigned color, YuiAlign align) {
    if (s)
        slice(b, r, s, strlen(s), font, color, align, b->node->spec.flags & YUI_WRAP ? YUI_DRAW_WRAP : 0);
}
static YuiRect inset(YuiRect r, int x, int y) {
    return (YuiRect){r.x + x, r.y + y, yu_max(0, r.w - 2 * x), yu_max(0, r.h - 2 * y)};
}
/* A host may rasterize a whole draw command into one texture. Bound runs
   around the visible area so the caret cannot pan beyond that texture.
   Shape extra characters at both edges and scissor adjacent tiles once. */
static void edit_slice(Brush b, YuiRect line, const char *s, size_t bytes, unsigned ink, unsigned flags) {
    if (!bytes) return;
    YuiRect visible = yui_clip(b.clip, line);
    if (!visible.w || !visible.h) return;
    enum { TILE = 640, BLEED = 32 };
    int width = yu_width(b.ui, s, bytes, YUI_BODY, false);
    if (width <= TILE) {
        slice(&b, line, s, bytes, YUI_BODY, ink, YUI_LEFT, flags);
        return;
    }
    int left = visible.x - line.x;
    int right = yu_min(width, left + visible.w);
    while (left < right) {
        int edge = yu_min(left + TILE, right);
        size_t first = yu_byte_near(b.ui, s, bytes, left - BLEED, false);
        size_t end = edge + BLEED >= width ? bytes : yu_byte_near(b.ui, s, bytes, edge + BLEED, false);
        if (end > first) {
            int start = yu_width(b.ui, s, first, YUI_BODY, false);
            b.clip = (YuiRect){line.x + left, visible.y, edge - left, visible.h};
            YuiRect r = {line.x + start, line.y, edge - start + BLEED, line.h};
            slice(&b, r, s + first, end - first, YUI_BODY, ink, YUI_LEFT, flags);
        }
        left = edge;
    }
}
static void preview_text(Brush *b, const YuiEdit *t, size_t first, size_t last) {
    const YuiRect r = b->node->rect;
    const YuiTheme *c = b->theme;
    int base = r.x + 11 - t->pan, x = base;
    int y = yu_coord(yu_edit_top(b->node) - (int64_t)t->line * LINE_HEIGHT);
    const char *runs[] = {t->data, b->ui->composition, t->data + last};
    size_t sizes[] = {first, strlen(runs[1]), t->length - last};
    for (int run = 0; run < 3; run++) {
        bool preedit = run == 1;
        size_t offset = 0;
        while (offset < sizes[run]) {
            size_t end = offset;
            while (end < sizes[run] && runs[run][end] != '\n') end++;
            if (y >= r.y + r.h) return;
            const char *s = runs[run] + offset;
            size_t bytes = end - offset;
            if (y + LINE_HEIGHT > r.y && bytes) {
                int w = yu_width(b->ui, s, bytes, YUI_BODY, false);
                YuiRect rect = {x, y, yu_max(w, 1), LINE_HEIGHT};
                if (preedit) {
                    fill(b, rect, c->tint, 0, 0, 0);
                    fill(b, (YuiRect){x, y + LINE_HEIGHT - 2, w, 1}, c->jade, 0, 0, 0);
                }
                edit_slice(*b, rect, s, bytes, preedit ? c->jade : c->ink,
                           YUI_DRAW_EDIT | (preedit ? YUI_DRAW_PREEDIT : 0));
                x += w;
            }
            if (end == sizes[run]) break;
            offset = end + 1;
            x = base;
            y += LINE_HEIGHT;
        }
    }
}
static void editor(Brush b, unsigned state) {
    const YuiNode *n = b.node;
    YuiEdit *t = n->spec.edit;
    YuiRect r = n->rect;
    const YuiTheme *c = b.theme;
    bool active = state & YUI_STYLE_FOCUSED, secret = n->spec.flags & YUI_SECRET;
    fill(&b, r, c->surface, c->fieldRadius,
         active                      ? c->jade
         : state & YUI_STYLE_HOVERED ? c->focusedLine
                                     : c->line,
         active ? 2 : 1);
    b.clip = yui_clip(inset(r, 10, 4), b.clip);
    int y = yu_edit_top(n);
    if (!t) {
        label(&b, inset(r, 11, 0), secret ? "" : n->spec.text, YUI_BODY, c->ink, YUI_LEFT);
        return;
    }
    size_t a = t->anchor < t->caret ? t->anchor : t->caret;
    size_t end = t->anchor > t->caret ? t->anchor : t->caret;
    if (active && yu_composing(b.ui, n)) {
        preview_text(&b, t, a, end);
        fill(&b, yui_caret_rect(b.ui), c->jade, 0, 0, 0);
        return;
    }
    if (!t->length)
        label(&b, (YuiRect){r.x + 11, y, r.w - 22, LINE_HEIGHT}, n->spec.hint, YUI_BODY, c->quiet,
              YUI_LEFT);
    int row = 0;
    for (size_t at = 0; at < t->length && y < r.y + r.h;) {
        size_t last = at;
        while (last < t->length && t->data[last] != '\n') last++;
        if (row++ >= t->line) {
            int x = r.x + 11 - t->pan;
            if (active && a < last && end > at && a < end) {
                int lo = yu_span(b.ui, n, at, a > at ? a : at),
                    hi = yu_span(b.ui, n, at, end < last ? end : last);
                fill(&b, (YuiRect){x + lo, y, hi - lo, LINE_HEIGHT}, c->press, 2, 0, 0);
            }
            unsigned ink = state & YUI_STYLE_DISABLED ? c->disabledInk : c->ink;
            if (secret) {
                const char mask[] = "********************************";
                size_t count = yu_chars(t->data + at, last - at);
                int step = yu_max(1, yu_width(b.ui, "*", 1, YUI_BODY, true));
                if (x < r.x - step) {
                    size_t skip = (size_t)((r.x - x) / step);
                    if (skip > count) skip = count;
                    count -= skip;
                    x += (int)skip * step;
                }
                while (count && x < r.x + r.w) {
                    int k = count > 32 ? 32 : (int)count;
                    slice(&b, (YuiRect){x, y, k * step, LINE_HEIGHT}, mask, k, YUI_BODY, ink, YUI_LEFT,
                          YUI_DRAW_EDIT);
                    x += k * step;
                    count -= k;
                }
            } else
                edit_slice(b, (YuiRect){x, y, r.w + t->pan, LINE_HEIGHT}, t->data + at, last - at, ink,
                           YUI_DRAW_EDIT);
            y += LINE_HEIGHT;
        }
        at = last + 1;
    }
    if (active && !(n->spec.flags & YUI_READ_ONLY)) {
        YuiRect caret = yui_caret_rect(b.ui);
        fill(&b, caret, c->jade, 0, 0, 0);
    }
}
static void draw(Brush b, unsigned state) {
    const YuiSpec *w = &b.node->spec;
    YuiRect r = b.node->rect;
    const YuiTheme *t = b.theme;
    bool active = state & YUI_STYLE_FOCUSED, marked = state & YUI_STYLE_SELECTED;
    unsigned ink = state & YUI_STYLE_DISABLED ? t->disabledInk : t->ink;
    switch (w->kind) {
    case YUI_PANEL:
    case YUI_MODAL:
    case YUI_MENU:
        elevation(b, r, t->cardRadius, w->kind == YUI_MODAL);
        fill(&b, r, t->surface, t->cardRadius, t->line, 1);
        break;
    case YUI_RULE:
        fill(&b, r, t->line, 0, 0, 0);
        break;
    case YUI_RICH_TEXT:
    case YUI_LABEL:
        if (w->paragraph) {
            const YuiParagraph *p = w->paragraph;
            int first = yu_max(0, b.clip.y - r.y) / p->height;
            int end = yu_min(p->count, (b.clip.y + b.clip.h - r.y + p->height - 1) / p->height);
            for (int i = first; i < end; i++) {
                YuiLine line = p->lines[i];
                if (line.start > p->bytes || line.length > p->bytes - line.start) continue;
                YuiRect row = {r.x, r.y + i * p->height, r.w, p->height};
                slice(&b, row, p->text + line.start, line.length, p->font, marked ? t->jade : ink,
                      YUI_LEFT, 0);
            }
        } else
            label(&b, r, w->text, marked ? YUI_STRONG : YUI_BODY, marked ? t->jade : ink, YUI_LEFT);
        break;
    case YUI_IMAGE:
        emit(&b, (YuiDraw){.shape = YUI_BITMAP, .box = r, .image = w->image});
        break;
    case YUI_BUTTON:
    case YUI_TAB_ITEM:
    case YUI_NOTICE:
    case YUI_ITEM: {
        YuiButtonRole role = w->style;
        if (w->kind == YUI_TAB_ITEM) role = marked ? YUI_BTN_TAB_ACTIVE : YUI_BTN_TAB;
        if (w->kind == YUI_NOTICE && role == YUI_BTN_PLAIN) role = YUI_BTN_SOFT;
        YuiButtonStyle s = yui_button_style(t, role, state);
        if (w->kind == YUI_ITEM && marked) {
            s.fill = t->tint;
            s.text = t->jade;
        }
        fill(&b, r, s.fill, s.radius, s.stroke, s.border ? 1 : 0);
        if (s.inset_focus) fill(&b, inset(r, 3, 3), s.fill, yu_max(0, s.radius - 3), s.text, 1);
        label(&b, inset(r, s.padding, 0), w->text, s.strong ? YUI_STRONG : YUI_BODY, s.text,
              s.align_left || w->kind == YUI_ITEM ? YUI_LEFT : YUI_CENTER);
        break;
    }
    case YUI_CHECKBOX: {
        if (state & (YUI_STYLE_HOVERED | YUI_STYLE_PRESSED)) fill(&b, r, t->hover, t->radius, 0, 0);
        YuiRect check = {r.x + 5, r.y + (r.h - 18) / 2, 18, 18};
        unsigned color = state & YUI_STYLE_DISABLED ? t->disabledInk : t->jade;
        fill(&b, check, marked ? color : t->surface, 5, active || marked ? color : t->focusedLine,
             active ? 2 : 1);
        if (marked) emit(&b, (YuiDraw){.shape = YUI_CHECK, .box = check, .color = t->surface});
        label(&b, (YuiRect){r.x + 32, r.y, r.w - 34, r.h}, w->text, YUI_BODY, ink, YUI_LEFT);
        break;
    }
    case YUI_FIELD:
        editor(b, state);
        break;
    case YUI_CHOICE: {
        bool open = w->id == b.ui->expanded;
        const char *text = w->text;
        const YuiOptions *o = w->options;
        if (o && o->selected >= 0 && o->selected < o->count) {
            const YuiItem *opt = &o->items[o->selected];
            text = opt->title ? opt->title : opt->id;
        }
        fill(&b, r, t->surface, t->fieldRadius, active || open ? t->jade : t->line,
             active || open ? 2 : 1);
        label(&b, (YuiRect){r.x + 12, r.y, r.w - 44, r.h}, text && *text ? text : w->hint, YUI_BODY,
              text && *text ? ink : t->quiet, YUI_LEFT);
        emit(&b, (YuiDraw){.shape = open ? YUI_CHEVRON_UP : YUI_CHEVRON_DOWN,
                           .box = {r.x + r.w - 29, r.y + (r.h - 16) / 2, 16, 16},
                           .color = t->sub});
        break;
    }
    case YUI_PROGRESS:
    case YUI_SLIDER: {
        bool slider = w->kind == YUI_SLIDER;
        int width = yu_max(0, r.w - (slider ? 16 : 0)), left = r.x + (slider ? 8 : 0), y = r.y + r.h / 2;
        int pos = w->limit > 0 ? yu_clamp((int64_t)width * w->value / w->limit, 0, width) : 0;
        fill(&b, (YuiRect){left, y - 3, width, 6}, t->line, 3, 0, 0);
        fill(&b, (YuiRect){left, y - 3, pos, 6}, t->jade, 3, 0, 0);
        if (slider)
            fill(&b, (YuiRect){left + pos - 8, y - 8, 16, 16}, t->surface, 8,
                 active ? t->bright : t->jade, active ? 3 : 2);
        break;
    }
    default:
        break;
    }
}
static void choice_emit(void *user, const YuiDraw *op) {
    emit((Brush *)user, *op);
}
static YuiItem choice_row(void *user, int index) {
    const YuiOptions *o = user;
    int k = o->map[index];
    return k >= 0 && k < o->count ? o->items[k] : (YuiItem){0};
}
void yui_paint(Yui *ui) {
    if (!ui || !ui->valid || !ui->ready || !ui->renderer.paint) return;
    const YuiTheme *t = ui->renderer.theme ? ui->renderer.theme : yui_default_theme();
    for (int layer = 0; layer <= ui->depth; layer++) {
        for (int i = 0; i < ui->count; i++) {
            YuiNode *n = &ui->nodes[i];
            if (n->layer != layer) continue;
            YuiInfo info;
            if (!n->clip.w || !n->clip.h || !yui_inspect(ui, i, &info)) continue;
            draw((Brush){ui, n, n->clip, t}, info.style_state);
        }
        for (int i = 0; i < ui->count; i++) {
            YuiNode *n = &ui->nodes[i];
            if (n->layer != layer || !yu_scroll(n) || !n->clip.w || !n->clip.h) continue;
            Brush b = {ui, n, n->clip, t};
            fill(&b, yu_thumb(n), t->focusedLine, 2, 0, 0);
        }
    }
    int i = yu_index(ui, ui->expanded);
    if (i >= 0) {
        const YuiNode *n = &ui->nodes[i];
        YuiOptions *o = n->spec.options;
        Brush b = {ui, n, ui->viewport, t};
        YuiPalette palette = {t->surface, t->line,  t->ink,   t->sub,         t->jade,
                              t->tint,    t->hover, t->press, t->fieldRadius, t->rowRadius};
        elevation(b, ui->popup.panel, t->fieldRadius, false);
        yui_draw_choice_list((YuiPainter){choice_emit, &b, &palette}, &o->state, ui->popup, choice_row, o,
                             "暂无选项");
    }
    ui->dirty = false;
}
