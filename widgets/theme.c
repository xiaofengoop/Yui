#include "yui/theme.h"

const YuiTheme *yui_default_theme(void) {
    static const YuiTheme defaults = YUI_THEME_INITIALIZER;
    return &defaults;
}
uint32_t yui_mix(uint32_t a, uint32_t b, unsigned amount) {
    if (amount >= 255) return b;
    unsigned result = 0;
    for (int i = 0; i <= 16; i += 8) {
        unsigned p = (a >> i) & 255, q = (b >> i) & 255;
        result |= ((p * (255 - amount) + q * amount + 127) / 255) << i;
    }
    return result;
}
YuiButtonStyle yui_button_style(const YuiTheme *t, YuiButtonRole role, unsigned state) {
    if (!t) t = yui_default_theme();
    bool disabled = (state & YUI_STYLE_DISABLED) != 0;
    bool down = !disabled && (state & YUI_STYLE_PRESSED);
    bool hot = down || (!disabled && (state & YUI_STYLE_HOVERED));
    bool selected = (state & YUI_STYLE_SELECTED) != 0;
    bool rail = role == YUI_BTN_RAIL || role == YUI_BTN_RAIL_PRIMARY || role == YUI_BTN_RAIL_ACTIVE ||
                role == YUI_BTN_RAIL_META || role == YUI_BTN_FOOT || role == YUI_BTN_TAB ||
                role == YUI_BTN_TAB_ACTIVE;
    bool icon = role == YUI_BTN_ICON || role == YUI_BTN_ICON_ACTIVE;
    bool tool = role == YUI_BTN_TEXT || role == YUI_BTN_DANGER || icon || role == YUI_BTN_CIRCLE ||
                role == YUI_BTN_STOP || role == YUI_BTN_FIELD_ACTION || role == YUI_BTN_TAG;
    bool solid =
        role == YUI_BTN_PRIMARY || role == YUI_BTN_CIRCLE || role == YUI_BTN_STOP || role == YUI_BTN_REMOVE;
    uint32_t base = rail ? t->sidebar : tool ? t->surface : t->paper;
    YuiButtonStyle s = {.background = base,
                         .fill = down       ? t->press
                                 : hot      ? t->hover
                                 : selected ? t->active
                                            : base,
                         .text = hot    ? t->jade
                                 : rail ? t->ink
                                        : t->sub,
                         .stroke = t->line,
                         .radius = t->radius,
                         .padding = rail ? 10 : 8,
                         .size = tool ? t->smallSize : t->bodySize,
                         .align_left = rail};
    if (role == YUI_BTN_TAG) {
        s.size = t->smallSize - 1;
        s.padding = 3;
        s.radius = 6;
        s.text = hot ? t->jade : t->sub;
    }
    if (role == YUI_BTN_AGENT) {
        s.strong = true;
        s.text = t->ink;
        s.align_left = true;
        s.padding = 7;
    }
    if (role == YUI_BTN_META || role == YUI_BTN_AMOUNT) {
        s.align_left = role == YUI_BTN_META;
        s.size = t->smallSize - 1;
        s.text = hot ? t->ink : t->quiet;
        s.padding = 5;
    }
    if (role == YUI_BTN_FOOT || role == YUI_BTN_TAB || role == YUI_BTN_TAB_ACTIVE) {
        s.text = role == YUI_BTN_FOOT && !hot ? t->sub : t->ink;
        s.size = role == YUI_BTN_FOOT ? t->bodySize : t->smallSize;
        s.radius = t->rowRadius;
        if (role == YUI_BTN_TAB_ACTIVE) {
            s.fill = t->active;
            s.strong = true;
        }
    }
    if (role == YUI_BTN_CHIP || icon || role == YUI_BTN_CIRCLE || role == YUI_BTN_STOP) s.radius = 64;
    if (role == YUI_BTN_RAIL_META) {
        s.size = t->smallSize;
        s.text = hot ? t->jade : t->sub;
        s.align_left = false;
    }
    if (role == YUI_BTN_SOFT || role == YUI_BTN_RAIL_ACTIVE || role == YUI_BTN_ICON_ACTIVE) {
        s.fill = hot ? t->press : t->tint;
        s.text = t->jade;
        s.strong = true;
    }
    if (role == YUI_BTN_STROKE || role == YUI_BTN_SELECTOR || role == YUI_BTN_CHIP ||
        role == YUI_BTN_RAIL_PRIMARY || role == YUI_BTN_ICON) {
        s.border = true;
        s.stroke = hot ? t->focusedLine : t->line;
        s.fill = down ? t->press : hot ? t->tint : t->surface;
        if (role == YUI_BTN_RAIL_PRIMARY) {
            s.strong = true;
            s.fill = down ? t->press : hot ? t->paper : t->surface;
        }
        if (role == YUI_BTN_STROKE) s.text = t->ink;
        if (role == YUI_BTN_SELECTOR) {
            s.align_left = true;
            s.padding = 12;
            s.text = t->ink;
            s.radius = t->fieldRadius;
        }
        if (role == YUI_BTN_CHIP) {
            s.size = t->smallSize;
            s.fill = down ? t->press : hot ? t->surface : t->paper;
        }
    }
    if (solid) {
        s.fill = disabled                ? t->disabled
                 : role == YUI_BTN_REMOVE ? t->warn
                 : role == YUI_BTN_STOP   ? t->ink
                 : down                  ? t->primaryDown
                 : hot                   ? t->primaryHover
                                         : t->jade;
        if (hot && role == YUI_BTN_REMOVE) s.fill = down ? yui_mix(t->warnHover, 0, 34) : t->warnHover;
        if (hot && role == YUI_BTN_STOP) s.fill = yui_mix(s.fill, 0, down ? 64 : 28);
        s.text = t->surface;
        s.strong = true;
    }
    if (role == YUI_BTN_DANGER) {
        s.text = t->warn;
        if (hot) s.fill = t->softWarn;
    }
    if (role == YUI_BTN_STROKE || role == YUI_BTN_PRIMARY || role == YUI_BTN_REMOVE || role == YUI_BTN_SOFT)
        s.size = t->smallSize;
    if (disabled) s.text = t->disabledInk;
    if ((state & YUI_STYLE_FOCUSED) && !disabled) {
        s.border = true;
        s.stroke = t->jade;
        s.inset_focus = solid;
    }
    return s;
}
