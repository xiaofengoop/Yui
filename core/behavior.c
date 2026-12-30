#include "yui/behavior.h"
#include <string.h>

YuiId yui_id(YuiId parent, const char *name) {
    YuiId key = (2166136261u ^ parent) * 16777619u;
    if (!name || !*name) return 0;
    while (*name) key = (key ^ (unsigned char)*name++) * 16777619u;
    return key ? key : 1;
}
static const char *const names[] = {"group",  "column", "row",    "panel", "scroll",   "modal",
                                    "menu",   "label",  "button", "field", "checkbox", "choice",
                                    "list",   "item",   "tab",    "image", "progress", "rule",
                                    "slider", "rich",   "notice"};
_Static_assert(sizeof(names) / sizeof(*names) == YUI_KIND_COUNT, "widget table");
const char *yui_kind_name(YuiKind kind) {
    return (unsigned)kind < YUI_KIND_COUNT ? names[kind] : "";
}
YuiKind yui_kind(const char *name) {
    if (name)
        for (int i = 0; i < YUI_KIND_COUNT; i++)
            if (!strcmp(names[i], name)) return (YuiKind)i;
    return YUI_KIND_COUNT;
}
bool yui_enabled(YuiTarget target) {
    return (unsigned)target.kind < YUI_KIND_COUNT && !(target.flags & (YUI_HIDDEN | YUI_INACTIVE));
}
bool yui_focusable(YuiTarget t) {
    if (!yui_enabled(t) || (t.flags & YUI_NO_FOCUS)) return false;
    switch (t.kind) {
    case YUI_BUTTON:
    case YUI_FIELD:
    case YUI_CHECKBOX:
    case YUI_CHOICE:
    case YUI_LIST:
    case YUI_ITEM:
    case YUI_TAB_ITEM:
    case YUI_SLIDER:
    case YUI_RICH_TEXT:
    case YUI_NOTICE:
        return true;
    default:
        return false;
    }
}
YuiIntent yui_activate(YuiTarget t) {
    if (!yui_enabled(t)) return YUI_HANDLED;
    switch (t.kind) {
    case YUI_CHECKBOX:
    case YUI_SLIDER:
        return (t.flags & YUI_READ_ONLY) ? YUI_HANDLED : YUI_CHANGE;
    case YUI_BUTTON:
    case YUI_ITEM:
    case YUI_TAB_ITEM:
    case YUI_NOTICE:
    case YUI_CHOICE:
        return (t.flags & YUI_READ_ONLY) ? YUI_HANDLED : YUI_INVOKE;
    default:
        return YUI_NATIVE;
    }
}
bool yui_enter_submits(bool composing, bool shift, bool control, bool touch) {
    return !composing && !shift && (!touch || control);
}
YuiIntent yui_key_intent(YuiTarget t, YuiKey key, unsigned mod) {
    if (!yui_enabled(t) || key == YUI_KEY_NONE) return YUI_NATIVE;
    if (mod & (YUI_COMPOSING | YUI_ALT)) return YUI_NATIVE;
    bool edit = t.kind == YUI_FIELD || t.kind == YUI_RICH_TEXT;
    if (key == YUI_KEY_ESCAPE) return (mod & YUI_REPEAT) ? YUI_HANDLED : YUI_CANCEL;
    if (key == YUI_KEY_TAB) return (mod & YUI_SHIFT) ? YUI_PREVIOUS : YUI_ADVANCE;
    if (edit) {
        if (mod & YUI_CONTROL) {
            if (key == YUI_KEY_A) return YUI_SELECT_ALL;
            if (key == YUI_KEY_C) return t.flags & YUI_SECRET ? YUI_HANDLED : YUI_COPY;
            if (key == YUI_KEY_X) return t.flags & (YUI_SECRET | YUI_READ_ONLY) ? YUI_HANDLED : YUI_CUT;
            if (key == YUI_KEY_V) return t.flags & YUI_READ_ONLY ? YUI_HANDLED : YUI_PASTE;
        }
        if (key != YUI_KEY_ENTER || t.flags & YUI_READ_ONLY) return YUI_NATIVE;
        if (t.flags & YUI_SUBMIT) {
            if (!yui_enter_submits(false, (mod & YUI_SHIFT) != 0, (mod & YUI_CONTROL) != 0,
                                   (mod & YUI_TOUCH) != 0))
                return (t.flags & YUI_MULTILINE) ? YUI_NEWLINE : YUI_NATIVE;
        } else if (t.flags & YUI_MULTILINE)
            return YUI_NEWLINE;
        return mod & YUI_REPEAT ? YUI_HANDLED : YUI_ACCEPT;
    }
    if ((t.kind == YUI_SLIDER || t.kind == YUI_LIST || t.kind == YUI_TAB_ITEM || t.kind == YUI_MENU ||
         t.kind == YUI_CHOICE || t.kind == YUI_SCROLL_VIEW) &&
        key >= YUI_KEY_LEFT && key <= YUI_KEY_PAGE_DOWN)
        return (t.flags & YUI_READ_ONLY) && t.kind == YUI_SLIDER ? YUI_HANDLED : YUI_ADJUST;
    if (key == YUI_KEY_SPACE || key == YUI_KEY_ENTER)
        return (mod & YUI_REPEAT) ? YUI_HANDLED : yui_activate(t);
    return YUI_NATIVE;
}
int yui_navigate(int current, int count, int page, YuiKey key, bool wrap) {
    if (count <= 0) return -1;
    int64_t pos = current;
    if (pos >= count || pos < 0) pos = -1;
    if (page < 1) page = 1;
    switch (key) {
    case YUI_KEY_HOME:
        return 0;
    case YUI_KEY_END:
        return count - 1;
    case YUI_KEY_PAGE_UP:
        pos -= page;
        break;
    case YUI_KEY_PAGE_DOWN:
        pos += page;
        break;
    case YUI_KEY_LEFT:
    case YUI_KEY_UP:
        if (wrap && pos <= 0) return count - 1;
        --pos;
        break;
    case YUI_KEY_RIGHT:
    case YUI_KEY_DOWN:
        if (wrap && pos == count - 1) return 0;
        ++pos;
        break;
    default:
        return (int)pos;
    }
    return pos < 0 ? 0 : pos >= count ? count - 1 : (int)pos;
}
void yui_press_begin(YuiPress *p, YuiId id, uint32_t revision, int x, int y) {
    if (p) *p = (YuiPress){id, revision, x, y, true, false};
}
void yui_press_move(YuiPress *p, int x, int y, int slop) {
    if (!p || !p->owned || slop < 0) return;
    int64_t dx = (int64_t)x - p->x, dy = (int64_t)y - p->y;
    if (dx > slop || dx < -slop || dy > slop || dy < -slop) p->drag = true;
}
void yui_press_cancel(YuiPress *p) {
    if (p) *p = (YuiPress){0};
}
bool yui_press_end(YuiPress *p, YuiId id, uint32_t revision) {
    bool activate = p && p->owned && !p->drag && p->id == id && id && p->revision == revision;
    yui_press_cancel(p);
    return activate;
}
