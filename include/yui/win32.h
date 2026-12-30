#ifndef YUI_WIN32_H
#define YUI_WIN32_H
#include "ui.h"
#include <windows.h>
#ifdef __cplusplus
extern "C" {
#endif
/* Optional host translator. No window creation, hook, timer or message pump.
   Initialize once to zero, assign ui/window, and update dpi/offset on resize.
   dpi=0 defaults to 96. offset is the UI origin in physical client pixels. */
typedef struct {
    Yui *ui;
    HWND window;
    UINT dpi;
    POINT offset;
    bool composing, captured, tracking;
    wchar_t surrogate;
    uint32_t ime_editor, surrogate_editor;
    unsigned char owned[256];
} YuiWin32;

/** Translate a Windows virtual key.
 * @param vkey Virtual key code from a keyboard message.
 * @return Portable key or YUI_KEY_NONE.
 */
YuiKey yui_win32_key(WPARAM vkey);

/** Translate one Unicode window message. May manage capture, IME and clipboard.
 * @param port Initialized adapter with the host window, context and current DPI.
 * @param message Original message number.
 * @param wparam Unmodified WPARAM.
 * @param lparam Unmodified LPARAM.
 * @return Signal for the host. Continue normal window processing for unhandled messages.
 */
YuiSignal yui_win32_message(YuiWin32 *port, UINT message, WPARAM wparam, LPARAM lparam);

/** Reposition the composition and candidate windows after layout or caret movement.
 * @param port Adapter for a focused Unicode window. Ignored without writable focus.
 */
void yui_win32_ime(YuiWin32 *port);
#ifdef __cplusplus
}
#endif
#endif
