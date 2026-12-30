#include "yui/page.h"
#include <string.h>

static bool visible(const YuiSlot *s, uint64_t bits) {
    return !(s->exclude & bits) && (s->require & bits) == s->require && !(s->spec.flags & YUI_HIDDEN);
}
static YuiSlot bind_slot(const YuiPage *page, const YuiSlot *slot) {
    YuiSlot row = *slot;
    YuiId root = page->root.id ? page->root.id : yui_id(0, page->root.name);
    if (!row.spec.id) row.spec.id = yui_id(root, row.spec.name);
    row.spec.flags |= page->root.flags & (YUI_INACTIVE | YUI_READ_ONLY);
    if (!row.spec.revision) row.spec.revision = page->root.revision;
    return row;
}
static bool valid_page(const YuiPage *p) {
    return p && p->count >= 0 && (p->count == 0 || p->slots);
}
bool yui_page_visit(const YuiPage *p, uint64_t bits, YuiEmit emit, void *host) {
    if (!valid_page(p) || !emit) return false;
    if (p->root.flags & YUI_HIDDEN) return true;
    const YuiSlot *pending = NULL;
    bool started = false;
    for (int i = 0; i < p->count; i++) {
        const YuiSlot *s = p->slots + i;
        if (!visible(s, bits)) continue;
        if (s->spec.kind == YUI_RULE) {
            if (started) pending = s;
            continue;
        }
        YuiSlot row = bind_slot(p, s);
        if (!row.spec.id || (unsigned)row.spec.kind >= YUI_KIND_COUNT) return false;
        if (pending) {
            YuiSlot line = bind_slot(p, pending);
            if (!line.spec.id || !emit(host, &line)) return false;
            pending = NULL;
        }
        if (!emit(host, &row)) return false;
        started = true;
    }
    return true;
}
typedef struct {
    const char *name;
    YuiSlot *result;
    bool found;
} Lookup;
static bool match_slot(void *host, const YuiSlot *s) {
    Lookup *query = host;
    if (s->spec.name && !strcmp(s->spec.name, query->name)) {
        *query->result = *s;
        query->found = true;
        return false;
    }
    return true;
}
bool yui_page_get(const YuiPage *p, uint64_t bits, const char *name, YuiSlot *result) {
    if (!name || !*name || !result) return false;
    Lookup query = {name, result, false};
    yui_page_visit(p, bits, match_slot, &query);
    return query.found;
}
YuiSignal yui_dispatch(const YuiSpec *s, YuiInput event) {
    if (!s || !s->id || event.id != s->id || s->revision != event.revision) return (YuiSignal){0};
    YuiTarget target = {s->kind, s->flags};
    YuiIntent intent = YUI_NATIVE;
    if (event.type == YUI_INPUT_ACTIVATE)
        intent = yui_activate(target);
    else if (event.type == YUI_INPUT_KEY)
        intent = yui_key_intent(target, event.key, event.modifiers);
    else if (event.type == YUI_INPUT_TEXT && s->kind == YUI_FIELD && yui_enabled(target) &&
             !(s->flags & YUI_READ_ONLY))
        intent = YUI_CHANGE;
    return (YuiSignal){intent != YUI_NATIVE, intent, s->id,
                       intent == YUI_CHANGE && s->kind == YUI_CHECKBOX ? !(s->flags & YUI_MARKED)
                                                                       : s->value};
}
const char *yui_intent_name(YuiIntent intent) {
    static const char *const names[] = {"native",  "handled",  "invoke", "change",   "cancel",
                                        "advance", "previous", "accept", "newline",  "adjust",
                                        "copy",    "cut",      "paste",  "selectAll"};
    _Static_assert(sizeof(names) / sizeof(*names) == YUI_SELECT_ALL + 1, "intent names");
    return (unsigned)intent <= YUI_SELECT_ALL ? names[intent] : "";
}
YuiKey yui_key(const char *name) {
    static const char *const keys[] = {"",          "Tab",        "Escape",   "Enter",     " ",
                                       "ArrowLeft", "ArrowRight", "ArrowUp",  "ArrowDown", "Home",
                                       "End",       "PageUp",     "PageDown", "Backspace", "Delete",
                                       "a",         "c",          "x",        "v"};
    _Static_assert(sizeof(keys) / sizeof(*keys) == YUI_KEY_COUNT, "key names");
    if (name)
        for (int i = 1; i < YUI_KEY_COUNT; i++)
            if (!strcmp(name, keys[i])) return (YuiKey)i;
    return YUI_KEY_NONE;
}
