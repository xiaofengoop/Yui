#include "internal.h"

YuiRect yui_clip(YuiRect a, YuiRect b) {
    int x = yu_max(a.x, b.x), y = yu_max(a.y, b.y);
    int64_t ar = (int64_t)a.x + a.w, br = (int64_t)b.x + b.w, ab = (int64_t)a.y + a.h,
            bb = (int64_t)b.y + b.h;
    return (YuiRect){x, y, yu_clamp((ar < br ? ar : br) - x, 0, INT32_MAX),
                     yu_clamp((ab < bb ? ab : bb) - y, 0, INT32_MAX)};
}
bool yui_contains(YuiRect r, int x, int y) {
    return r.w > 0 && r.h > 0 && x >= r.x && y >= r.y && x < (int64_t)r.x + r.w && y < (int64_t)r.y + r.h;
}

static bool reasonable(int v) {
    return v >= -16777216 && v <= 16777216;
}

static bool bounds(YuiRect r) {
    return reasonable(r.x) && reasonable(r.y) && reasonable(r.w) && reasonable(r.h);
}

YuiPopup yui_popup_place(YuiPlacement p, int count) {
    YuiPopup out = {0};
    YuiRect v = p.viewport, f = p.field;
    if (count < 0 || !bounds(v) || !bounds(f) || !bounds(p.avoid) || !reasonable(p.header_bottom) ||
        p.inset < 0 || p.inset > 4096 || p.caption < 0 || p.caption > 4096 || p.gap < 0 || p.gap > 4096 ||
        p.row_height <= 0 || p.row_height > 65536 || v.w <= 2 * p.inset ||
        v.h < 2 * p.inset + p.row_height || f.w <= 0 || f.h <= 0 || p.limit <= 0 || p.limit > 4096)
        return out;

    int pad = 2 * p.inset;
    int width = yu_min(v.w, yu_max(f.w, p.min_width));
    if (width <= pad) return out;
    int x = p.align_end ? f.x + f.w - width : f.x;
    x = yu_max(v.x, yu_min(v.x + v.w - width, x));
    int want = yu_min(p.limit, yu_max(count, 1));
    int minimum = yu_min(want, 3) * p.row_height + pad;
    int bottom = f.y + f.h + p.gap, top = f.y - p.caption - p.gap;
    int below = v.y + v.h - bottom, above = top - v.y;
    int inside = yu_min(above, top - p.header_bottom);
    bool covers = p.avoid.w > 0 && p.avoid.h > 0 && x + width > p.avoid.x && x < p.avoid.x + p.avoid.w &&
                  bottom + want * p.row_height + pad + p.gap > p.avoid.y &&
                  bottom < p.avoid.y + p.avoid.h;
    /* Keep a short scrollable list between the editor and the action row
       when a full-height menu would hide the dialog title or close button. */
    int clear = covers ? yu_min(below, p.avoid.y - bottom - p.gap) : below;
    int short_list = yu_min(want, 2) * p.row_height + pad;
    bool up = (below < minimum && above > below) ||
              (covers &&
               (inside >= minimum || (p.allow_over_header && clear < short_list && above >= minimum)));
    if (p.side && (p.side < 0 ? above : below) >= p.row_height + pad) up = p.side < 0;
    if (up && inside < minimum && clear >= short_list) up = false;
    int room = up ? (inside >= minimum ? inside : above) : below;
    if (!up && clear >= p.row_height + pad) room = clear;
    int page = yu_max(1, yu_min(want, (room - pad) / p.row_height));
    int h = page * p.row_height + pad;
    int y = yu_max(v.y, yu_min(v.y + v.h - h, up ? top - h : bottom));
    out.panel = (YuiRect){x, y, width, h};
    out.list = (YuiRect){x + p.inset, y + p.inset, width - pad, h - pad};
    out.row_height = p.row_height;
    out.page = page;
    out.above = up;
    return out;
}

YuiRect yui_scroll_thumb(const YuiChoice *s, YuiPopup popup) {
    YuiRect r = popup.list;
    if (!s || !s->open || popup.page < 1 || s->count <= popup.page || r.h < 1 || r.w < 16)
        return (YuiRect){0};
    int h = yu_max(yu_min(18, r.h), (int)((int64_t)r.h * popup.page / s->count));
    int range = s->count - popup.page;
    int first = yu_min(yu_max(s->first, 0), range);
    int y = (int)((int64_t)first * (r.h - h) / range);
    return (YuiRect){r.x + r.w - 5, r.y + y, 4, h};
}

bool yui_scroll_track(const YuiChoice *s, YuiPopup popup, int x, int y) {
    if (!yui_scroll_thumb(s, popup).w) return false;
    YuiRect r = popup.list;
    return yui_contains((YuiRect){r.x + r.w - 10, r.y, 12, r.h}, x, y);
}

int yui_choice_hit(const YuiChoice *s, YuiPopup popup, int x, int y) {
    if (!s || !s->open || popup.row_height <= 0 || !yui_contains(popup.list, x, y)) return -1;
    if (yui_scroll_track(s, popup, x, y)) return -1;
    int i = s->first + (y - popup.list.y) / popup.row_height;
    return i < s->count ? i : -1;
}
