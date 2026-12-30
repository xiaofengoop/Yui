#ifndef YUI_THEME_H
#define YUI_THEME_H
#include "theme_data.h"
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* No control IDs, pointers to application state or native color encodings.
   A host can keep several palettes in flight and resolve the same event
   against each without re-running its command handler. Colors are 0xRRGGBB. */
typedef enum {
    YUI_BTN_PLAIN,
    YUI_BTN_RAIL,
    YUI_BTN_SOFT,
    YUI_BTN_PRIMARY,
    YUI_BTN_STROKE,
    YUI_BTN_TEXT,
    YUI_BTN_CIRCLE,
    YUI_BTN_CHIP,
    YUI_BTN_SELECTOR,
    YUI_BTN_DANGER,
    YUI_BTN_RAIL_PRIMARY,
    YUI_BTN_RAIL_ACTIVE,
    YUI_BTN_RAIL_META,
    YUI_BTN_ICON,
    YUI_BTN_ICON_ACTIVE,
    YUI_BTN_STOP,
    YUI_BTN_REMOVE,
    YUI_BTN_AGENT,
    YUI_BTN_FOOT,
    YUI_BTN_META,
    YUI_BTN_AMOUNT,
    YUI_BTN_TAB,
    YUI_BTN_TAB_ACTIVE,
    YUI_BTN_FIELD_ACTION,
    YUI_BTN_TAG,
    YUI_BTN_COUNT
} YuiButtonRole;
enum { YUI_STYLE_HOVERED = 1, YUI_STYLE_PRESSED = 2, YUI_STYLE_DISABLED = 4, YUI_STYLE_FOCUSED = 8, YUI_STYLE_SELECTED = 16 };
typedef struct {
    uint32_t background, fill, text, stroke;
    int radius, padding, size;
    bool border, align_left, strong, inset_focus;
} YuiButtonStyle;

/** Access the default theme without allocating.
 * @return Immutable static theme. Make a copy for custom colors and sizes.
 */
const YuiTheme *yui_default_theme(void);

/** Resolve button appearance without changing input state.
 * @param theme Theme or NULL for built-in defaults.
 * @param role Visual button role.
 * @param state Combination of YUI_STYLE_* bits.
 * @return Resolved colors, metrics and emphasis by value.
 */
YuiButtonStyle yui_button_style(const YuiTheme *theme, YuiButtonRole role, unsigned state);

/** Interpolate two RGB colors one channel at a time.
 * @param a Start color in 0xRRGGBB.
 * @param b End color in 0xRRGGBB.
 * @param amount Weight of the end color from 0 to 255, saturated at 255.
 * @return Rounded RGB result.
 */
uint32_t yui_mix(uint32_t a, uint32_t b, unsigned amount);
#ifdef __cplusplus
}
#endif
#endif
