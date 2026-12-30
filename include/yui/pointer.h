#ifndef YUI_POINTER_H
#define YUI_POINTER_H
#include "paint.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Optional coordinate adapter for surfaces that don't provide their own
   list semantics. Keep one gesture per input stream. Cancel on lost capture. */
typedef enum { YUI_MOVE, YUI_DOWN_AT, YUI_UP_AT, YUI_WHEEL, YUI_LOST } YuiPointerType;
typedef struct {
    YuiPointerType type;
    int x, y, lines;
} YuiPointer;
typedef struct {
    int target, start_y, start_first;
    uint32_t revision;
    bool dragging;
} YuiGesture;

/** Route one pointer sample. An outside down owns the matching release.
 * @param s Mutable choice state.
 * @param g Persistent zero-initialized gesture per pointer stream.
 * @param field Field rectangle.
 * @param popup Current panel and row geometry.
 * @param input Position and action, with wheel distance in rows. Send YUI_LOST on capture loss.
 * @return Menu action result. Forward only YUI_PASS to the underlying host.
 */
YuiResult yui_choice_pointer(YuiChoice *s, YuiGesture *g, YuiRect field, YuiPopup popup,
                             YuiPointer input);

#ifdef __cplusplus
}
#endif
#endif
