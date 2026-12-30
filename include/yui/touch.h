#ifndef YUI_TOUCH_H
#define YUI_TOUCH_H
#include "ui.h"
#ifdef __cplusplus
extern "C" {
#endif
/* An OS touch sequence may contain multiple contacts. The first down chooses
   the receiver for the whole sequence. Lifting that contact never transfers
   a pending click to another finger. Zero-initialize one router per stream. */
typedef struct {
    uint32_t primary;
    bool active, owned, lifted;
} YuiTouch;
typedef enum {
    YUI_TOUCH_BEGIN,
    YUI_TOUCH_ADD,
    YUI_TOUCH_MOVE,
    YUI_TOUCH_REMOVE,
    YUI_TOUCH_END,
    YUI_TOUCH_CANCEL
} YuiContact;

/** Route a multi-contact stream using the first contact as owner.
 * @param ui Mounted context.
 * @param touch One zero-initialized router per stream.
 * @param event Contact transition, including cancel on interruption.
 * @param id Platform contact ID, stable for that contact.
 * @param x Logical pointer X.
 * @param y Logical pointer Y.
 * @return Signal for this sample. Secondary fingers do not inherit a pending click.
 */
YuiSignal yui_touch(Yui *ui, YuiTouch *touch, YuiContact event, uint32_t id, int x, int y);
#ifdef __cplusplus
}
#endif
#endif
