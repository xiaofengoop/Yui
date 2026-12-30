#include "yui/android.h"
#include <string.h>

YuiKey yui_android_key(int32_t code) {
    switch (code) {
    case AKEYCODE_BACK:
    case AKEYCODE_ESCAPE:
        return YUI_KEY_ESCAPE;
    case AKEYCODE_TAB:
        return YUI_KEY_TAB;
    case AKEYCODE_DPAD_CENTER:
    case AKEYCODE_NUMPAD_ENTER:
    case AKEYCODE_ENTER:
        return YUI_KEY_ENTER;
    case AKEYCODE_SPACE:
        return YUI_KEY_SPACE;
    case AKEYCODE_DPAD_LEFT:
        return YUI_KEY_LEFT;
    case AKEYCODE_DPAD_RIGHT:
        return YUI_KEY_RIGHT;
    case AKEYCODE_DPAD_UP:
        return YUI_KEY_UP;
    case AKEYCODE_DPAD_DOWN:
        return YUI_KEY_DOWN;
    case AKEYCODE_MOVE_HOME:
        return YUI_KEY_HOME;
    case AKEYCODE_MOVE_END:
        return YUI_KEY_END;
    case AKEYCODE_PAGE_UP:
        return YUI_KEY_PAGE_UP;
    case AKEYCODE_PAGE_DOWN:
        return YUI_KEY_PAGE_DOWN;
    case AKEYCODE_DEL:
        return YUI_KEY_BACKSPACE;
    case AKEYCODE_FORWARD_DEL:
        return YUI_KEY_DELETE;
    case AKEYCODE_A:
        return YUI_KEY_A;
    case AKEYCODE_C:
        return YUI_KEY_C;
    case AKEYCODE_V:
        return YUI_KEY_V;
    case AKEYCODE_X:
        return YUI_KEY_X;
    default:
        return YUI_KEY_NONE;
    }
}
static YuiSignal keyboard(YuiAndroid *p, const AInputEvent *e) {
    int32_t action = AKeyEvent_getAction(e), code = AKeyEvent_getKeyCode(e);
    if (action != AKEY_EVENT_ACTION_DOWN && action != AKEY_EVENT_ACTION_UP) return (YuiSignal){0};
    int32_t meta = AKeyEvent_getMetaState(e);
    unsigned flags = 0;
    if (meta & AMETA_CTRL_ON) flags |= YUI_CONTROL;
    if (meta & AMETA_SHIFT_ON) flags |= YUI_SHIFT;
    if (meta & (AMETA_ALT_ON | AMETA_META_ON)) flags |= YUI_ALT;
    if (AKeyEvent_getRepeatCount(e)) flags |= YUI_REPEAT;
    bool up = action == AKEY_EVENT_ACTION_UP;
    YuiSignal r = yui_feed(p->ui, (YuiInput){.type = up ? YUI_INPUT_KEY_UP : YUI_INPUT_KEY,
                                             .key = yui_android_key(code),
                                             .modifiers = flags});
    if ((unsigned)code < 512) {
        uint32_t *word = &p->held[(unsigned)code / 32];
        uint32_t bit = 1u << ((unsigned)code % 32);
        bool owned = (*word & bit) != 0;
        if (up) {
            *word &= ~bit;
            return (YuiSignal){.handled = owned, .intent = owned ? YUI_HANDLED : YUI_NATIVE};
        }
        if (r.handled) *word |= bit;
        if (owned && !r.handled) return (YuiSignal){.handled = true, .intent = YUI_HANDLED};
    }
    return r;
}
static int logical(float v, float offset, float density) {
    double n = ((double)v - offset) / (density > 0 ? density : 1);
    if (!(n >= -16777216.0)) return -16777216;
    if (n > 16777216.0) return 16777216;
    return (int)n - ((double)(int)n > n);
}
YuiSignal yui_android_event(YuiAndroid *p, const AInputEvent *e) {
    if (!p || !p->ui || !e) return (YuiSignal){0};
    if (AInputEvent_getType(e) == AINPUT_EVENT_TYPE_KEY) return keyboard(p, e);
    if (AInputEvent_getType(e) != AINPUT_EVENT_TYPE_MOTION ||
        !(AInputEvent_getSource(e) & AINPUT_SOURCE_CLASS_POINTER))
        return (YuiSignal){0};
    int32_t raw = AMotionEvent_getAction(e);
    int32_t action = raw & AMOTION_EVENT_ACTION_MASK;
    size_t count = AMotionEvent_getPointerCount(e);
    if (action == AMOTION_EVENT_ACTION_CANCEL) {
        if (p->touch.active) return yui_touch(p->ui, &p->touch, YUI_TOUCH_CANCEL, 0, 0, 0);
        return yui_feed(p->ui, (YuiInput){.type = YUI_INPUT_LOST});
    }
    if (action == AMOTION_EVENT_ACTION_HOVER_EXIT) {
        p->ui->hover = 0;
        p->ui->dirty = true;
        return (YuiSignal){0};
    }
    size_t i = (unsigned)(raw & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >>
               AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
    if (action == AMOTION_EVENT_ACTION_MOVE && p->touch.active) {
        for (i = 0; i < count; i++)
            if ((uint32_t)AMotionEvent_getPointerId(e, i) == p->touch.primary) break;
    }
    if (i >= count)
        return (YuiSignal){.handled = p->touch.owned,
                           .intent = p->touch.owned ? YUI_HANDLED : YUI_NATIVE};
    int x = logical(AMotionEvent_getX(e, i), p->offset_x, p->density);
    int y = logical(AMotionEvent_getY(e, i), p->offset_y, p->density);
    uint32_t id = (uint32_t)AMotionEvent_getPointerId(e, i);
    if (action == AMOTION_EVENT_ACTION_SCROLL) {
        int delta = logical(-48 * AMotionEvent_getAxisValue(e, AMOTION_EVENT_AXIS_VSCROLL, i), 0, 1);
        return yui_feed(
            p->ui, (YuiInput){.type = YUI_INPUT_WHEEL, .x = x, .y = y, .delta = delta, .pointer = id});
    }
    if (action == AMOTION_EVENT_ACTION_HOVER_MOVE || action == AMOTION_EVENT_ACTION_HOVER_ENTER)
        return yui_feed(p->ui, (YuiInput){.type = YUI_INPUT_MOVE, .x = x, .y = y, .pointer = id});
    if (AMotionEvent_getToolType(e, i) == AMOTION_EVENT_TOOL_TYPE_MOUSE) {
        if (action != AMOTION_EVENT_ACTION_DOWN && action != AMOTION_EVENT_ACTION_UP &&
            action != AMOTION_EVENT_ACTION_MOVE)
            return (YuiSignal){0};
        return yui_feed(p->ui, (YuiInput){.type = action == AMOTION_EVENT_ACTION_DOWN ? YUI_INPUT_DOWN
                                                  : action == AMOTION_EVENT_ACTION_UP ? YUI_INPUT_UP
                                                                                      : YUI_INPUT_MOVE,
                                          .x = x,
                                          .y = y,
                                          .pointer = id});
    }
    YuiContact type;
    switch (action) {
    case AMOTION_EVENT_ACTION_DOWN:
        type = YUI_TOUCH_BEGIN;
        break;
    case AMOTION_EVENT_ACTION_POINTER_DOWN:
        type = YUI_TOUCH_ADD;
        break;
    case AMOTION_EVENT_ACTION_MOVE:
        type = YUI_TOUCH_MOVE;
        break;
    case AMOTION_EVENT_ACTION_POINTER_UP:
        type = YUI_TOUCH_REMOVE;
        break;
    case AMOTION_EVENT_ACTION_UP:
        type = YUI_TOUCH_END;
        break;
    default:
        return (YuiSignal){0};
    }
    return yui_touch(p->ui, &p->touch, type, id, x, y);
}
YuiSignal yui_android_text(YuiAndroid *p, const char *text, bool composing) {
    if (!p || !p->ui || !yui_wants_text(p->ui)) return (YuiSignal){0};
    return yui_feed(p->ui,
                    (YuiInput){.type = composing ? YUI_INPUT_COMPOSE : YUI_INPUT_TEXT, .text = text});
}
void yui_android_blur(YuiAndroid *p) {
    if (!p) return;
    yui_feed(p->ui, (YuiInput){.type = YUI_INPUT_BLUR});
    p->touch = (YuiTouch){0};
    memset(p->held, 0, sizeof(p->held));
}
