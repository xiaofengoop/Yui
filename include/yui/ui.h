#ifndef YUI_UI_H
#define YUI_UI_H
#include "behavior.h"
#include "edit.h"
#include "pointer.h"
#include "theme.h"
#ifdef __cplusplus
extern "C" {
#endif

#define YUI_ABI_VERSION 2
enum { YUI_ROOT = -1, YUI_MAX_LAYERS = 16, YUI_MAX_DEPTH = 64 };

typedef struct {
    const YuiItem *items;
    int count, selected; /* selected is a catalog index. Use -1 for no current selection. */
    int *map; /* Borrowed scratch storage for the open menu. */
    int capacity; /* Number of ints, at least count + 1. */
    YuiChoice state;
} YuiOptions;
/* Cached, measured text. A layout borrows its source and the caller's line
   array. Reflow on width or font changes, not on every frame. */
typedef struct {
    uint32_t start, length;
} YuiLine;
typedef struct {
    const char *text;
    size_t bytes;
    const YuiLine *lines;
    int count, height;
    YuiFont font;
} YuiParagraph;
typedef struct {
    YuiId id;
    YuiKind kind;
    unsigned flags;
    YuiRect box; /* Local coordinates. Zero dimensions stretch on the cross axis. */
    int grow, gap, pad; /* Weight for extra space, sibling spacing and inner padding. */
    YuiButtonRole style;
    const char *name, *text, *hint;
    int value, limit, step;
    uintptr_t image;
    int *scroll;
    YuiEdit *edit;
    YuiOptions *options;
    const YuiParagraph *paragraph; /* Optional label/rich-text line layout. */
    uint32_t revision;             /* Change when an id is rebound to different content. */
    /* Optional distinct persistent storage for the previous scroll limit.
       Keep a view pinned when it was at the end, preserve manual scroll
       otherwise. Initialize to zero for a log, -1 to start at the top. */
    int *follow_end;
} YuiSpec;
typedef struct {
    YuiSpec spec;
    YuiRect rect, clip;
    int parent, first, last, next, depth, overflow, layer;
    unsigned inherited;
} YuiNode;
/** Measure an exact UTF-8 slice using the fonts used for painting.
 * @param host Renderer context.
 * @param text Borrowed UTF-8 bytes, not necessarily NUL-terminated.
 * @param bytes Number of readable bytes.
 * @param font Requested font role.
 * @return Nonnegative advance in logical units.
 */
typedef int (*YuiMeasure)(void *host, const char *text, size_t bytes, YuiFont font);
typedef struct {
    void *host;
    YuiPaint paint;
    YuiMeasure measure;
    const YuiTheme *theme;
    /* Opt into translucent shadows and modal backdrops. */
    unsigned capabilities;
} YuiRenderer;
enum { YUI_RENDER_ALPHA = 1 };
typedef enum {
    YUI_INPUT_MOVE,
    YUI_INPUT_DOWN,
    YUI_INPUT_UP,
    YUI_INPUT_WHEEL,
    YUI_INPUT_LOST,
    YUI_INPUT_KEY,
    YUI_INPUT_KEY_UP,
    YUI_INPUT_TEXT,
    YUI_INPUT_COMPOSE,
    YUI_INPUT_ACTIVATE,
    YUI_INPUT_BLUR
} YuiInputType;
typedef struct {
    YuiInputType type;
    int x, y, delta; /* logical pixels. Positive wheel delta scrolls down. */
    unsigned modifiers;
    YuiKey key;
    const char *text; /* UTF-8 commit or preedit. Empty preedit cancels composition. */
    YuiId id;         /* accessible activation or optional focus target */
    uint32_t revision, pointer; /* Zero revision skips the optional stale-event check in yui_feed.
                                  For yui_dispatch the revision must always match exactly. */
    /* Optional token from yui_editor_token for delayed keyboard/IME input.
       A stale event is consumed without modifying another editor. */
    uint32_t editor;
} YuiInput;
typedef struct {
    bool handled;
    YuiIntent intent;
    YuiId id;
    int value; /* CHANGE gives a checkbox state, catalog index or slider value.
                  ADJUST reports a scroll offset. Read field text through YuiEdit. */
} YuiSignal;
typedef struct {
    YuiId id, restore;
} YuiLayer;
typedef struct {
    YuiNode *nodes;
    int count, capacity, modal, scroll_start;
    YuiRect viewport;
    YuiId focus, hover, expanded, scroll_id, outside_scope;
    uint32_t option_revision, focus_revision, outside_revision;
    YuiPress press;
    YuiPopup popup;
    YuiGesture gesture;
    uint32_t capture, keys;
    bool valid, ready, thumb, dirty;
    YuiLayer layers[YUI_MAX_LAYERS];
    int depth;
    char composition[256];
    YuiRenderer renderer;
    uint32_t editor, editor_serial;
    int pointer_x, pointer_y; /* Last sample applied to the active press. */
} Yui;

/** Measure and wrap UTF-8 at code point boundaries. Reflow when width or font changes.
 * @param out Receives a paragraph borrowing text and storage, cleared on failure.
 * @param storage Caller-owned line array. May contain partial results on failure.
 * @param capacity Number of slots. At most bytes + 1 are needed.
 * @param text Readable UTF-8 source.
 * @param bytes Length in bytes excluding any NUL.
 * @param width Positive logical line width. One oversized glyph still advances.
 * @param line_height Positive height of one line in logical units.
 * @param font Font passed to the measuring callback.
 * @param renderer Optional measuring backend, or NULL for approximate widths.
 * @return Total height, or zero for invalid input, excessive height or insufficient slots.
 */
int yui_wrap(YuiParagraph *out, YuiLine *storage, size_t capacity, const char *text, size_t bytes,
             int width, int line_height, YuiFont font, const YuiRenderer *renderer);

/** Intersect half-open rectangles in the same coordinate system.
 * @param a First rectangle.
 * @param b Second rectangle.
 * @return Nonnegative extents. An empty intersection has zero width or height.
 */
YuiRect yui_clip(YuiRect a, YuiRect b);

/** Start a tree, retaining the previous interaction state. Pair with yui_end.
 * @param ui One context per host surface. Zero it once before the first call.
 * @param nodes Host node storage, borrowed until the next begin along with all referenced data.
 * @param capacity Number of nodes, from 1 through 65536.
 * @param viewport Positive logical bounds with top-left origin.
 * @param renderer Callbacks, context and theme valid for the mounted tree.
 */
void yui_begin(Yui *ui, YuiNode *nodes, int capacity, YuiRect viewport, YuiRenderer renderer);

/** Append a node during construction. A failed add invalidates this mount.
 * @param ui Context between begin and end.
 * @param parent Earlier container index, or YUI_ROOT for a top-level node.
 * @param spec Shallow copy with a unique nonzero ID. Increment revision when rebinding content.
 * @return Node index, or -1 on invalid input or exhausted capacity.
 */
int yui_add(Yui *ui, int parent, YuiSpec spec);

/** Finish layout and reconcile focus, capture and modal layers.
 * @param ui Context with a pending tree. Call even after a failed add.
 * @return True for a usable tree. A failed mount drops pending input and cannot be painted. A second
 *     end returns false.
 */
bool yui_end(Yui *ui);

/** Find a node by stable ID in a valid tree.
 * @param ui Current context.
 * @param id Nonzero control ID.
 * @return Borrowed node until the next begin, or NULL when absent.
 */
const YuiNode *yui_find(const Yui *ui, YuiId id);

/** Hit-test a finished layout, respecting clips, popup and modal scope.
 * @param ui Mounted context.
 * @param x Logical X.
 * @param y Logical Y.
 * @return Topmost target ID, or zero for no target. Disabled controls can block hits.
 */
YuiId yui_hit(const Yui *ui, int x, int y);

/** Move focus and reveal a target in scrolling ancestors.
 * @param ui Mounted context.
 * @param id Focusable ID, or zero to clear focus.
 * @return True on success. Hidden, disabled and out-of-scope targets are rejected.
 */
bool yui_focus(Yui *ui, YuiId id);

/** Deliver one input event synchronously to a finished tree.
 * @param ui Mutable context. Rebuild after a model change affecting geometry or visibility.
 * @param event Logical input. Borrowed text is NUL-terminated. Send LOST on lost capture and BLUR on
 *     focus loss.
 * @return Only forward unhandled events. Apply intent, id and value to the host model.
 */
YuiSignal yui_feed(Yui *ui, YuiInput event);

/** Check whether committed text can go to the focused editor.
 * @param ui Mounted context.
 * @return True for a writable field with edit storage.
 */
bool yui_wants_text(const Yui *ui);

/** Snapshot the focused editor before an asynchronous IME or paste request.
 * @param ui Mounted context. Use the token only in this instance.
 * @return Nonzero token for this writable focus lifetime, or zero when inactive. Set YuiInput.editor
 *     when delivering the result.
 */
uint32_t yui_editor_token(const Yui *ui);

/** Check if pointer samples must keep going to this UI.
 * @param ui Context owning the pointer stream.
 * @return True until release or cancellation of a press or popup gesture.
 */
bool yui_captured(const Yui *ui);

/** Locate the current editing caret for IME placement.
 * @param ui Mounted context.
 * @return Logical caret rectangle, or an empty rectangle without writable focus.
 */
YuiRect yui_caret_rect(const Yui *ui);

/** Emit clipped commands synchronously in layer order and clear dirty after drawing.
 * @param ui Mounted context with a paint callback. Do not rebuild during a callback. Invalid trees
 *     are ignored.
 */
void yui_paint(Yui *ui);

/* Safe, text-free diagnostic snapshot. Flags/rectangles match hit testing. */
typedef struct {
    YuiId id, parent;
    YuiKind kind;
    YuiRect rect, clip;
    uint32_t revision;
    unsigned flags, style_state;
    int layer;
    bool blocked; /* Behind another modal or popup. */
} YuiInfo;

/** Read geometry and interaction state without copying user text.
 * @param ui Mounted context.
 * @param index Node index in construction order.
 * @param out Snapshot destination, unchanged on failure.
 * @return True for a valid index and output on a completed tree.
 */
bool yui_inspect(const Yui *ui, int index, YuiInfo *out);
#ifdef __cplusplus
}
#endif
#endif
