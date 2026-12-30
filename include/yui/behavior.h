#ifndef YUI_BEHAVIOR_H
#define YUI_BEHAVIOR_H
#include <stdint.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Shared semantics for hosts with native views and hosts with a draw list.
   A zero id means no target. Use a stable id, independent of display order. */
typedef uint32_t YuiId;
typedef enum {
    YUI_GROUP,
    YUI_COLUMN,
    YUI_ROW,
    YUI_PANEL,
    YUI_SCROLL_VIEW,
    YUI_MODAL,
    YUI_MENU,
    YUI_LABEL,
    YUI_BUTTON,
    YUI_FIELD,
    YUI_CHECKBOX,
    YUI_CHOICE,
    YUI_LIST,
    YUI_ITEM,
    YUI_TAB_ITEM,
    YUI_IMAGE,
    YUI_PROGRESS,
    YUI_RULE,
    YUI_SLIDER,
    YUI_RICH_TEXT,
    YUI_NOTICE,
    YUI_KIND_COUNT
} YuiKind;
enum {
    YUI_HIDDEN = 1,
    YUI_INACTIVE = 2,
    YUI_READ_ONLY = 4,
    YUI_MARKED = 8,
    YUI_REQUIRED = 16,
    YUI_MULTILINE = 32,
    YUI_SECRET = 64,
    YUI_SUBMIT = 128,
    YUI_DEFAULT = 256,
    YUI_DISMISSIBLE = 512,
    YUI_FLOATING = 1024,
    YUI_NO_FOCUS = 2048,
    YUI_PASS_THROUGH = 4096,
    YUI_WRAP = 8192,
    YUI_HORIZONTAL = 16384,
    YUI_NO_AUTO_SELECT = 32768,
    YUI_ICON_ONLY = 65536,
    YUI_DISCLOSURE = 131072
};
typedef enum {
    YUI_KEY_NONE,
    YUI_KEY_TAB,
    YUI_KEY_ESCAPE,
    YUI_KEY_ENTER,
    YUI_KEY_SPACE,
    YUI_KEY_LEFT,
    YUI_KEY_RIGHT,
    YUI_KEY_UP,
    YUI_KEY_DOWN,
    YUI_KEY_HOME,
    YUI_KEY_END,
    YUI_KEY_PAGE_UP,
    YUI_KEY_PAGE_DOWN,
    YUI_KEY_BACKSPACE,
    YUI_KEY_DELETE,
    YUI_KEY_A,
    YUI_KEY_C,
    YUI_KEY_X,
    YUI_KEY_V,
    YUI_KEY_COUNT
} YuiKey;
enum { YUI_SHIFT = 1, YUI_CONTROL = 2, YUI_ALT = 4, YUI_COMPOSING = 8, YUI_REPEAT = 16, YUI_TOUCH = 32 };
typedef enum {
    YUI_NATIVE,
    YUI_HANDLED,
    YUI_INVOKE,
    YUI_CHANGE,
    YUI_CANCEL,
    YUI_ADVANCE,
    YUI_PREVIOUS,
    YUI_ACCEPT,
    YUI_NEWLINE,
    YUI_ADJUST,
    YUI_COPY,
    YUI_CUT,
    YUI_PASTE,
    YUI_SELECT_ALL
} YuiIntent;
typedef struct {
    YuiKind kind;
    unsigned flags;
} YuiTarget;
typedef struct {
    YuiId id;
    uint32_t revision;
    int x, y;
    bool owned, drag;
} YuiPress;

/** Derive a deterministic control ID from a stable name.
 * @param parent Parent ID, or zero for a root.
 * @param stable_name Nonempty, case-sensitive UTF-8 key.
 * @return Nonzero ID, or zero for a missing name. Check for collisions at mount.
 */
YuiId yui_id(YuiId parent, const char *stable_name);

/** Look up the portable name of a control.
 * @param kind Control kind to describe.
 * @return Static string, empty for an invalid kind.
 */
const char *yui_kind_name(YuiKind kind);

/** Parse a control kind.
 * @param name Exact name from yui_kind_name, or NULL.
 * @return Matching kind, or YUI_KIND_COUNT when unknown.
 */
YuiKind yui_kind(const char *name);

/** Check visibility and activation flags.
 * @param target Kind and effective flags, including inherited flags.
 * @return True for a valid, visible and active kind. Read-only controls can still take focus.
 */
bool yui_enabled(YuiTarget target);

/** Test eligibility for keyboard focus.
 * @param target Kind and effective flags. The caller checks modal scope.
 * @return True if enabled, focusable and not marked YUI_NO_FOCUS.
 */
bool yui_focusable(YuiTarget target);

/** Reduce an activation without changing the model.
 * @param target Kind and effective flags of the control.
 * @return Requested intent, YUI_HANDLED to suppress activation, or YUI_NATIVE to defer.
 */
YuiIntent yui_activate(YuiTarget target);

/** Map a key to an action without mutating a control.
 * @param target Control kind and flags.
 * @param key Logical key, independent of OS scan codes.
 * @param modifiers Bit mask including Shift, Control, composition and repeat state.
 * @return Action for the host, or YUI_NATIVE for native handling.
 */
YuiIntent yui_key_intent(YuiTarget target, YuiKey key, unsigned modifiers);

/** Apply the submit shortcut policy.
 * @param composing True while an IME owns the key.
 * @param shift Shift held for a line break.
 * @param control Control held to allow touch submission.
 * @param touch True for the touch keyboard policy.
 * @return True when Enter should submit.
 */
bool yui_enter_submits(bool composing, bool shift, bool control, bool touch);

/** Move an index within a linear collection.
 * @param current Current index, or -1 for no selection.
 * @param count Item count.
 * @param page Page length in items, clamped to at least one.
 * @param key Direction, Home, End or page key.
 * @param wrap Allow arrow keys to wrap at either end.
 * @return New index, or -1 for no item or an unchanged empty selection.
 */
int yui_navigate(int current, int count, int page, YuiKey key, bool wrap);

/** Replace any pending press with a new one.
 * @param p Writable press state for one pointer.
 * @param id Target ID. Zero tracks an outside press.
 * @param revision Content revision at pointer down.
 * @param x Logical starting X.
 * @param y Logical starting Y.
 */
void yui_press_begin(YuiPress *p, YuiId id, uint32_t revision, int x, int y);

/** Permanently disqualify a press once movement exceeds the tolerance.
 * @param p Press started with yui_press_begin.
 * @param x Logical pointer X.
 * @param y Logical pointer Y.
 * @param slop Maximum allowed movement per axis. Negative disables this check.
 */
void yui_press_move(YuiPress *p, int x, int y, int slop);

/** Drop ownership and clear the pending press.
 * @param p Press to reset, or NULL.
 */
void yui_press_cancel(YuiPress *p);

/** Check the release and clear ownership even if it does not match.
 * @param p Pending press.
 * @param id Target under the pointer on release.
 * @param revision Current revision of that target.
 * @return True for a non-drag press on the same nonzero ID and revision.
 */
bool yui_press_end(YuiPress *p, YuiId id, uint32_t revision);
#ifdef __cplusplus
}
#endif
#endif
