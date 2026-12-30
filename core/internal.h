#ifndef YUI_INTERNAL_H
#define YUI_INTERNAL_H
#include "yui/ui.h"
static inline int yu_min(int a, int b) {
    return a < b ? a : b;
}
static inline int yu_max(int a, int b) {
    return a > b ? a : b;
}
static inline int yu_clamp(int64_t v, int lo, int hi) {
    return v < lo ? lo : v > hi ? hi : (int)v;
}
static inline int yu_coord(int64_t v) {
    return yu_clamp(v, -16777216, 16777216);
}
static inline YuiTarget yu_target(const YuiNode *n) {
    return (YuiTarget){n->spec.kind, n->spec.flags | n->inherited};
}
static inline bool yu_container(YuiKind k) {
    return k <= YUI_MENU || k == YUI_LIST;
}
static inline bool yu_scroll(const YuiNode *n) {
    return n->spec.scroll && (n->spec.kind == YUI_SCROLL_VIEW || n->spec.kind == YUI_LIST);
}
static inline bool yu_field(const YuiNode *n) {
    return n->spec.kind == YUI_FIELD && n->spec.edit;
}
int yu_index(const Yui *ui, YuiId id);
bool yu_inside(const Yui *ui, int i, int scope);
bool yu_interactive(const Yui *ui, int index);
bool yu_focus(Yui *ui, YuiId id, bool reveal);
void yu_arrange(Yui *ui);
void yu_place_popup(Yui *ui, int i);
YuiRect yu_thumb(const YuiNode *n);
void yu_close_popup(Yui *ui);
int yu_width(const Yui *ui, const char *s, size_t n, YuiFont font, bool secret);
void yu_edit_reveal(Yui *ui, int i);
size_t yu_edit_hit(const Yui *ui, const YuiNode *n, int x, int y);
#endif
