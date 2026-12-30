#include "yui/touch.h"

static YuiSignal result(bool handled) {
    return (YuiSignal){.handled = handled, .intent = handled ? YUI_HANDLED : YUI_NATIVE};
}
YuiSignal yui_touch(Yui *ui, YuiTouch *t, YuiContact type, uint32_t id, int x, int y) {
    if (!ui || !t || (unsigned)type > YUI_TOUCH_CANCEL) return result(false);
    YuiInput event = {.type = YUI_INPUT_DOWN, .x = x, .y = y, .modifiers = YUI_TOUCH, .pointer = id};
    if (type == YUI_TOUCH_BEGIN) {
        if (t->active && t->owned && !t->lifted && ui->capture == t->primary)
            yui_feed(ui, (YuiInput){.type = YUI_INPUT_LOST});
        YuiSignal r = yui_feed(ui, event);
        *t = (YuiTouch){id, true, r.handled, false};
        return r;
    }
    if (!t->active) return result(false);
    bool finish = type == YUI_TOUCH_END || type == YUI_TOUCH_CANCEL;
    YuiSignal r = result(t->owned);
    if (t->owned && !t->lifted && type != YUI_TOUCH_ADD) {
        if (type == YUI_TOUCH_CANCEL || (finish && id != t->primary)) {
            if (ui->capture == t->primary) yui_feed(ui, (YuiInput){.type = YUI_INPUT_LOST});
        } else if (id == t->primary) {
            event.type = type == YUI_TOUCH_MOVE ? YUI_INPUT_MOVE : YUI_INPUT_UP;
            r = yui_feed(ui, event);
            if (!r.handled) r = result(true);
            t->lifted = event.type == YUI_INPUT_UP;
        }
    }
    if (finish) *t = (YuiTouch){0};
    return r;
}
