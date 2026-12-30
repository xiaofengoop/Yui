#ifndef YUI_PAINT_H
#define YUI_PAINT_H
#include "choice.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Units are supplied by the host. Rectangles are half-open. */
typedef struct {
    int x, y, w, h;
} YuiRect;

typedef struct {
    YuiRect viewport, field, avoid;
    int header_bottom, caption, gap, inset, row_height;
    int min_width, limit;
    bool align_end, allow_over_header;
    int side; /* 0 automatic, -1 keep above, 1 keep below while filtering. */
} YuiPlacement;
typedef struct {
    YuiRect panel, list;
    int page, row_height;
    bool above;
} YuiPopup;

/** Check a half-open rectangle.
 * @param r Rectangle in logical units.
 * @param x Horizontal position.
 * @param y Vertical position.
 * @return True inside the left and top edges and strictly before the right and bottom edges.
 */
bool yui_contains(YuiRect r, int x, int y);

/** Place a list near its field, accounting for placement limits.
 * @param p Viewport, anchor, obstacles, margins, row height and page limit in one coordinate system.
 * @param count Filtered count. Zero reserves one empty row.
 * @return Panel, row region and visible row count. A zero page means no usable layout.
 */
YuiPopup yui_popup_place(YuiPlacement p, int count);

/** Compute the scrollbar handle for a list.
 * @param s Current filtered menu.
 * @param popup Placement corresponding to the same projection.
 * @return Thumb in logical coordinates, empty if scrolling is unavailable.
 */
YuiRect yui_scroll_thumb(const YuiChoice *s, YuiPopup popup);

/** Hit-test the scrollbar strip including its wider drag area.
 * @param s Filtered menu.
 * @param popup Current placement.
 * @param x Pointer X.
 * @param y Pointer Y.
 * @return True when a press should scroll instead of selecting a row.
 */
bool yui_scroll_track(const YuiChoice *s, YuiPopup popup, int x, int y);

/** Hit-test a row while excluding the scrollbar.
 * @param s Filtered menu.
 * @param popup Current placement, synchronized with yui_choice_page.
 * @param x Pointer X.
 * @param y Pointer Y.
 * @return Zero-based index in the projection, or -1 outside a selectable row.
 */
int yui_choice_hit(const YuiChoice *s, YuiPopup popup, int x, int y);

/* Host resolves text with its own fonts. Clip/ellipsize text to box, align
   vertically to its center. Draw commands are synchronous, colors 0xRRGGBB. */
typedef enum { YUI_BOX, YUI_TEXT, YUI_CHECK, YUI_CHEVRON_UP, YUI_CHEVRON_DOWN, YUI_BITMAP } YuiShape;
typedef enum { YUI_BODY, YUI_SMALL, YUI_STRONG, YUI_CAPTION, YUI_MONO } YuiFont;
typedef enum { YUI_LEFT, YUI_CENTER, YUI_RIGHT } YuiAlign;
enum { YUI_DRAW_WRAP = 1, YUI_DRAW_EDIT = 2, YUI_DRAW_PREEDIT = 4, YUI_DRAW_ALPHA = 8 };
typedef struct {
    YuiShape shape;
    YuiRect box;
    uint32_t color, border;
    int radius, stroke;
    const char *text;
    YuiFont font;
    YuiAlign align;
    /* Tree rendering supplies a clip and owner. Direct choice painters keep
       these zero. Non-zero byte counts describe a slice without a terminator. */
    YuiRect clip;
    uint32_t owner;
    uintptr_t image;
    uint32_t text_bytes, flags;
    /* Used with YUI_DRAW_ALPHA, otherwise fully opaque. Straight alpha. */
    uint8_t opacity;
} YuiDraw;
/** Receive one draw command in submission order.
 * @param host Painter context.
 * @param op Temporary command. Copy text before returning if drawing later.
 *     Read text_bytes bytes when positive, otherwise use the NUL terminator.
 */
typedef void (*YuiPaint)(void *host, const YuiDraw *op);
typedef struct {
    uint32_t surface, line, ink, muted, accent, hover, selected, pressed;
    int field_radius, row_radius;
} YuiPalette;
typedef struct {
    YuiPaint emit;
    void *host;
    const YuiPalette *palette; /* NULL uses the built-in theme. */
} YuiPainter;

/** Read the built-in choice colors and radii.
 * @return Pointer to immutable static data. Copy before customizing.
 */
const YuiPalette *yui_default_palette(void);

enum { YUI_SELECTED = 1, YUI_POINTED = 2, YUI_PRESSED = 4, YUI_INLINE_DETAIL = 8 };

/** Emit a single choice row synchronously.
 * @param painter Callback, context and optional palette.
 * @param area Row rectangle.
 * @param item Borrowed display strings.
 * @param flags YUI_SELECTED, YUI_POINTED, YUI_PRESSED and YUI_INLINE_DETAIL bits.
 */
void yui_draw_choice_row(YuiPainter painter, YuiRect area, YuiItem item, unsigned flags);

/** Draw the current value and disclosure arrow.
 * @param painter Synchronous painter.
 * @param area Field rectangle.
 * @param value Selected label, possibly NULL.
 * @param placeholder Fallback text for a missing or empty value.
 * @param active Highlight the field when focused.
 * @param open Draw an expanded indicator when true.
 */
void yui_draw_choice_field(YuiPainter painter, YuiRect area, const char *value, const char *placeholder,
                           bool active, bool open);
/** Look up a row during synchronous drawing.
 * @param source Caller-owned row source.
 * @param visible_index Index into the full filtered map, including the scroll offset.
 * @return Item whose strings stay valid through the draw call.
 */
typedef YuiItem (*YuiRowAt)(void *source, int visible_index);

/** Draw the panel, visible rows and thumb for an open menu.
 * @param painter Synchronous painter. Copy strings if queuing commands.
 * @param s Read-only projection.
 * @param popup Placement synchronized with the current page length.
 * @param row Supplies each visible projection item, required even for empty lists.
 * @param source Opaque context passed to row.
 * @param empty Optional text for a list with no results.
 */
void yui_draw_choice_list(YuiPainter painter, const YuiChoice *s, YuiPopup popup, YuiRowAt row,
                          void *source, const char *empty);

#ifdef __cplusplus
}
#endif
#endif
