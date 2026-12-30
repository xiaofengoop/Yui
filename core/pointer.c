#include "yui/pointer.h"

enum { NO_TARGET, FIELD, ROWS, OUTSIDE, THUMB };

static YuiResult scroll(YuiChoice *s, int64_t top) {
    int i = top <= 0 ? 0 : top >= s->count ? s->count : (int)top;
    return yui_choice_event(s, (YuiEvent){YUI_SCROLL, i, 0});
}

static YuiResult drag(YuiChoice *s, YuiGesture *g, YuiPopup popup, int y) {
    if (!s->open || s->revision != g->revision) return YUI_CONSUME;
    if (g->target == THUMB) {
        int space = popup.list.h - yui_scroll_thumb(s, popup).h;
        if (space > 0) {
            int64_t delta = ((int64_t)y - g->start_y) * (s->count - popup.page);
            return scroll(s, g->start_first + (delta + (delta < 0 ? -space : space) / 2) / space);
        }
    }
    if (g->target == ROWS && popup.row_height > 0) {
        int64_t dy = (int64_t)g->start_y - y;
        if (dy > 6 || dy < -6) g->dragging = true;
        if (g->dragging)
            return scroll(s, g->start_first +
                                 (dy + (dy < 0 ? -1 : 1) * (popup.row_height / 2)) / popup.row_height);
    }
    return YUI_CONSUME;
}

YuiResult yui_choice_pointer(YuiChoice *s, YuiGesture *g, YuiRect field, YuiPopup popup, YuiPointer p) {
    if (!s || !g) return YUI_PASS;
    bool on_field = yui_contains(field, p.x, p.y);
    bool on_list = s->open && yui_contains(popup.panel, p.x, p.y);
    int hit = yui_choice_hit(s, popup, p.x, p.y);
    switch (p.type) {
    case YUI_DOWN_AT:
        if (g->target) return YUI_CONSUME;
        if (!on_field && !s->open) return YUI_PASS;
        g->target = on_list ? ROWS : on_field ? FIELD : OUTSIDE;
        g->start_y = p.y;
        g->start_first = s->first;
        g->revision = s->revision;
        g->dragging = false;
        if (yui_scroll_track(s, popup, p.x, p.y)) {
            YuiRect thumb = yui_scroll_thumb(s, popup);
            g->target = THUMB;
            if (p.y < thumb.y || p.y >= thumb.y + thumb.h) {
                scroll(s, (int64_t)s->first + (p.y < thumb.y ? -s->page : s->page));
                g->start_first = s->first;
            }
            return YUI_CONSUME;
        }
        if (on_list) return yui_choice_event(s, (YuiEvent){YUI_PRESS, hit, 0});
        if (!on_field) return yui_choice_event(s, (YuiEvent){YUI_DISMISS, 0, 0});
        return YUI_CONSUME;
    case YUI_MOVE:
        if (!g->target) {
            if (on_list) return yui_choice_event(s, (YuiEvent){YUI_HOVER, hit, 0});
            return on_field ? YUI_CONSUME : YUI_PASS;
        }
        return drag(s, g, popup, p.y);
    case YUI_UP_AT: {
        int target = g->target;
        if (target == NO_TARGET) return YUI_PASS;
        /* Hosts can coalesce every move between a press and its release. */
        if (target == THUMB || target == ROWS) drag(s, g, popup, p.y);
        g->target = NO_TARGET;
        if (s->revision != g->revision) return YUI_CONSUME;
        if (target == FIELD && on_field) return yui_choice_event(s, (YuiEvent){YUI_TOGGLE, 0, 0});
        if (target == ROWS && s->open)
            return yui_choice_event(s, (YuiEvent){YUI_RELEASE, g->dragging ? -1 : hit, 0});
        return YUI_CONSUME;
    }
    case YUI_WHEEL:
        if (!s->open || (!on_list && !on_field)) return YUI_PASS;
        if (g->target) g->target = OUTSIDE; /* The wheel supersedes the held drag. */
        return scroll(s, (int64_t)s->first + p.lines);
    case YUI_LOST:
        if (!g->target) return YUI_PASS;
        g->target = NO_TARGET;
        yui_choice_event(s, (YuiEvent){YUI_CAPTURE_LOST, 0, 0});
        return YUI_CONSUME;
    }
    return YUI_PASS;
}
