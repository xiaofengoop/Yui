#ifndef YUI_ANDROID_H
#define YUI_ANDROID_H
#include "touch.h"
#include <android/input.h>
#ifdef __cplusplus
extern "C" {
#endif
/* The application keeps the looper, ANativeWindow and input connection.
   Feed pointer coordinates in window pixels. Offset is the UI surface origin
   in that window, density is pixels per logical unit (zero defaults to one). */
typedef struct {
    Yui *ui;
    float density, offset_x, offset_y;
    YuiTouch touch;
    uint32_t held[16];
} YuiAndroid;

/** Translate an Android key code.
 * @param code NDK AKEYCODE value.
 * @return Portable key or YUI_KEY_NONE.
 */
YuiKey yui_android_key(int32_t code);

/** Translate a key, pointer, touch or wheel event from a native input queue.
 * @param port Adapter with current density, offsets and mounted UI.
 * @param event Borrowed event. The host still finishes it on its input queue.
 * @return Host action and handled status. Unsupported sources are unhandled.
 */
YuiSignal yui_android_event(YuiAndroid *port, const AInputEvent *event);

/** Deliver synchronous UTF-8 from the current input connection. Use yui_feed with an editor token for
 * delayed events.
 * @param port Adapter with a writable field in focus.
 * @param utf8 NUL-terminated standard UTF-8. Empty preedit cancels composition.
 * @param composing True for a preedit, false for a committed string.
 * @return Edit signal, unhandled if there is no writable focus.
 */
YuiSignal yui_android_text(YuiAndroid *port, const char *utf8, bool composing);

/** Clear focus, capture, touch ownership and held keys on window focus loss.
 * @param port Adapter to reset. Its UI and scale settings remain bound.
 */
void yui_android_blur(YuiAndroid *port);
#ifdef __cplusplus
}
#endif
#endif
