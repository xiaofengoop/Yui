#include "yui/choice.h"
#include <limits.h>

static unsigned char fold(unsigned char c) {
    return c >= 'A' && c <= 'Z' ? (unsigned char)(c + ('a' - 'A')) : c;
}

bool yui_matches(const char *text, const char *query) {
    if (!query || !*query) return true;
    for (; text && *text; ++text) {
        const char *p = text, *q = query;
        while (*q && fold((unsigned char)*p) == fold((unsigned char)*q)) {
            ++p;
            ++q;
        }
        if (!*q) return true;
    }
    return false;
}

static bool same(const char *a, const char *b, bool ignore_case) {
    if (!a || !b) return false;
    while (*a && *b) {
        if (*a != *b && (!ignore_case || fold((unsigned char)*a) != fold((unsigned char)*b)))
            return false;
        ++a;
        ++b;
    }
    return !*a && !*b;
}

static int clamp(int v, int lo, int hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

static int max_top(const YuiChoice *s) {
    return s->count > s->page ? s->count - s->page : 0;
}

static void reveal(YuiChoice *s) {
    if (s->cursor < s->first) s->first = s->cursor;
    if (s->cursor - s->first >= s->page) s->first = s->cursor - s->page + 1;
    s->first = clamp(s->first, 0, max_top(s));
}

void yui_choice_page(YuiChoice *s, int rows) {
    if (!s) return;
    int old = s->page;
    s->page = clamp(rows, 1, INT_MAX / 2);
    if (old != s->page) s->first = s->cursor < s->page ? 0 : s->cursor - s->page / 2;
    reveal(s);
}

bool yui_choice_filter(YuiChoice *s, const YuiItem *items, int count, YuiFilter filter, int *map,
                       int capacity) {
    if (!s || count < 0 || count >= INT_MAX / 2 || (count && !items) || !map || capacity <= count)
        return false;
    const char *q = filter.query ? filter.query : "";
    bool editing = filter.editable && filter.editing;
    int n = 0, checked = -1, exact = -1, alias = -1;
    for (int i = 0; i < count; ++i) {
        const YuiItem *item = &items[i];
        if (!item->id) continue;
        if (*q && ((!*item->id && filter.editable) ||
                   !(yui_matches(item->id, q) || yui_matches(item->title, q) ||
                     yui_matches(item->detail, q) || yui_matches(item->alias, q))))
            continue;
        if (editing && *q) {
            if (same(item->id, q, false)) exact = n;
            if (same(item->alias, q, true)) alias = n;
        }
        if (!editing && same(item->id, filter.value, false)) checked = n;
        map[n++] = i;
    }
    if (exact < 0) exact = alias;
    if (editing && *q && exact < 0) map[n++] = YUI_CUSTOM;
    if (!editing && !*q && checked < 0 && filter.editable && filter.include_current && filter.value &&
        *filter.value) {
        checked = n;
        map[n++] = YUI_CUSTOM;
    }
    s->count = n;
    s->checked = checked;
    s->cursor = exact >= 0 ? exact : checked >= 0 ? checked : n ? 0 : -1;
    s->pressed = -1;
    s->first = 0;
    s->open = true;
    if (!++s->revision) ++s->revision;
    yui_choice_page(s, s->page);
    return true;
}

static YuiResult close_menu(YuiChoice *s, YuiResult result) {
    s->open = false;
    s->pressed = -1;
    return result;
}

YuiResult yui_choice_event(YuiChoice *s, YuiEvent event) {
    if (!s || (event.revision && event.revision != s->revision)) return YUI_PASS;
    YuiAction action = event.action;
    if (!s->open)
        return action == YUI_UP || action == YUI_DOWN || action == YUI_TOGGLE ? YUI_REQUEST_OPEN
                                                                              : YUI_PASS;

    int row = event.row;
    bool valid = row >= 0 && row < s->count;
    switch (action) {
    case YUI_ESCAPE:
        return close_menu(s, YUI_REVERT);
    case YUI_DISMISS:
    case YUI_TOGGLE:
        return close_menu(s, YUI_CLOSE);
    case YUI_TAB:
        return close_menu(s, YUI_PASS);
    case YUI_ENTER:
        return close_menu(s, s->cursor >= 0 && s->cursor < s->count ? YUI_COMMIT : YUI_CLOSE);
    case YUI_ACTIVATE:
        if (!valid) return YUI_PASS;
        s->cursor = row;
        return close_menu(s, YUI_COMMIT);
    case YUI_CAPTURE_LOST:
        s->pressed = -1;
        return YUI_CONSUME;
    case YUI_PRESS:
        s->pressed = valid ? row : -1;
        if (valid) s->cursor = row;
        return YUI_CONSUME;
    case YUI_RELEASE: {
        bool commit = valid && s->pressed == row;
        s->pressed = -1;
        if (!commit) return YUI_CONSUME;
        s->cursor = row;
        return close_menu(s, YUI_COMMIT);
    }
    case YUI_HOVER:
        if (valid && (s->pressed < 0 || s->pressed == row)) s->cursor = row;
        return YUI_CONSUME;
    case YUI_SCROLL:
        s->pressed = -1;
        s->first = clamp(row, 0, max_top(s));
        return YUI_CONSUME;
    case YUI_UP:
        s->cursor = s->cursor <= 0 ? s->count - 1 : s->cursor - 1;
        break;
    case YUI_DOWN:
        s->cursor = s->cursor >= s->count - 1 ? 0 : s->cursor + 1;
        break;
    case YUI_HOME:
        s->cursor = 0;
        break;
    case YUI_END:
        s->cursor = s->count - 1;
        break;
    case YUI_PAGE_UP:
        s->cursor = clamp(s->cursor - s->page, 0, s->count - 1);
        break;
    case YUI_PAGE_DOWN:
        s->cursor = clamp(s->cursor + s->page, 0, s->count - 1);
        break;
    default:
        return YUI_PASS;
    }
    if (!s->count) s->cursor = -1;
    s->pressed = -1;
    reveal(s);
    return YUI_CONSUME;
}
