#include "yui/paint.h"
#include "default_palette.h"
#include <stddef.h>

const YuiPalette *yui_default_palette(void) {
    static const YuiPalette palette = YUI_PALETTE_INITIALIZER;
    return &palette;
}

static const YuiPalette *colors(YuiPainter p) {
    return p.palette ? p.palette : yui_default_palette();
}

static void send(YuiPainter p, YuiDraw op) {
    if (p.emit && op.box.w > 0 && op.box.h > 0) p.emit(p.host, &op);
}

static void text(YuiPainter p, YuiRect r, const char *s, YuiFont font, uint32_t color, YuiAlign align) {
    if (s && *s)
        send(p,
             (YuiDraw){
                 .shape = YUI_TEXT, .box = r, .color = color, .text = s, .font = font, .align = align});
}

void yui_draw_choice_field(YuiPainter p, YuiRect r, const char *value, const char *placeholder,
                           bool active, bool open) {
    const YuiPalette *t = colors(p);
    bool focused = active || open, empty = !value || !*value;
    send(p, (YuiDraw){.shape = YUI_BOX,
                      .box = r,
                      .color = t->surface,
                      .border = focused ? t->accent : t->line,
                      .radius = t->field_radius,
                      .stroke = focused ? 2 : 1});
    text(p, (YuiRect){r.x + 12, r.y, r.w - 48, r.h}, empty ? placeholder : value, YUI_BODY,
         empty ? t->muted : t->ink, YUI_LEFT);
    if (r.w >= 32 && r.h >= 16)
        send(p, (YuiDraw){.shape = open ? YUI_CHEVRON_UP : YUI_CHEVRON_DOWN,
                          .box = {r.x + r.w - 28, r.y + (r.h - 16) / 2, 16, 16},
                          .color = open ? t->accent : t->muted});
}

void yui_draw_choice_row(YuiPainter p, YuiRect r, YuiItem item, unsigned flags) {
    const YuiPalette *t = colors(p);
    bool chosen = (flags & YUI_SELECTED) != 0, hot = (flags & YUI_POINTED) != 0;
    if (hot || (flags & YUI_PRESSED)) {
        uint32_t fill = flags & YUI_PRESSED ? t->pressed : t->hover;
        send(p, (YuiDraw){.shape = YUI_BOX,
                          .box = {r.x, r.y + 1, r.w, r.h - 2},
                          .color = fill,
                          .radius = t->row_radius});
    }
    bool check = chosen && r.w >= 60 && r.h >= 17;
    if (check)
        send(p, (YuiDraw){.shape = YUI_CHECK,
                          .box = {r.x + r.w - 29, r.y + (r.h - 17) / 2, 17, 17},
                          .color = t->accent});
    int left = r.x + 12, width = r.w - (check ? 48 : 24);
    bool detail = item.detail && *item.detail;
    bool stacked = detail && !(flags & YUI_INLINE_DETAIL) && r.h >= 48;
    if (item.tag && *item.tag && width >= (detail && !stacked ? 190 : 134) && r.h >= 24) {
        YuiRect badge = {left + width - 52, r.y + (r.h - 22) / 2, 52, 22};
        send(p,
             (YuiDraw){
                 .shape = YUI_BOX, .box = badge, .color = hot ? t->surface : t->selected, .radius = 6});
        text(p, badge, item.tag, YUI_CAPTION, t->accent, YUI_CENTER);
        width -= 60;
    }
    if (detail && !stacked && width >= 104) {
        int side = width * 2 / 5;
        text(p, (YuiRect){left + width - side, r.y, side, r.h}, item.detail, YUI_MONO, t->muted,
             YUI_RIGHT);
        width -= side + 6;
    }
    int top = stacked ? r.y + (r.h - 42) / 2 : r.y;
    text(p, (YuiRect){left, top, width, stacked ? 22 : r.h},
         item.title && *item.title ? item.title : item.id, chosen ? YUI_STRONG : YUI_SMALL,
         chosen ? t->accent : t->ink, YUI_LEFT);
    if (stacked) text(p, (YuiRect){left, top + 22, width, 20}, item.detail, YUI_MONO, t->muted, YUI_LEFT);
}

void yui_draw_choice_list(YuiPainter p, const YuiChoice *s, YuiPopup popup, YuiRowAt row, void *source,
                          const char *empty) {
    if (!s || !s->open || !row || !popup.page) return;
    const YuiPalette *t = colors(p);
    send(p, (YuiDraw){.shape = YUI_BOX,
                      .box = popup.panel,
                      .color = t->surface,
                      .border = t->line,
                      .radius = t->field_radius + 3,
                      .stroke = 1});
    if (!s->count) text(p, popup.list, empty, YUI_SMALL, t->muted, YUI_CENTER);
    YuiRect thumb = yui_scroll_thumb(s, popup);
    YuiRect r = popup.list;
    r.h = popup.row_height;
    if (thumb.w) r.w -= 10;
    for (int j = 0; j < popup.page && s->first + j < s->count; ++j) {
        int i = s->first + j;
        unsigned state = (s->checked == i ? YUI_SELECTED : 0) | (s->cursor == i ? YUI_POINTED : 0) |
                         (s->pressed == i ? YUI_PRESSED : 0);
        yui_draw_choice_row(p, r, row(source, i), state);
        r.y += r.h;
    }
    if (thumb.w) {
        uint32_t tint = ((t->muted & 0xfefefeu) >> 1) + ((t->line & 0xfefefeu) >> 1);
        send(p, (YuiDraw){.shape = YUI_BOX, .box = thumb, .color = tint, .radius = 2});
    }
}
