#ifndef YUI_EDIT_LAYOUT_H
#define YUI_EDIT_LAYOUT_H
#include "../core/internal.h"

/* Shared metrics keep pointer hit-testing, IME and drawing in sync.
   A host that does not call yui_paint need not link the default painter. */
enum { LINE_HEIGHT = 22 };
size_t yu_chars(const char *text, size_t bytes);
int yu_edit_top(const YuiNode *n);
bool yu_composing(const Yui *ui, const YuiNode *n);
int yu_span(const Yui *ui, const YuiNode *n, size_t a, size_t b);
size_t yu_byte_near(const Yui *ui, const char *s, size_t bytes, int at, bool secret);
#endif
