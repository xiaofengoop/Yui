#ifndef YUI_CHOICE_H
#define YUI_CHOICE_H
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* UTF-8 strings are borrowed for one call. Empty IDs are valid default options.
   A non-empty alias is an alternative, unambiguous spelling of the ID in an editor. */
typedef struct {
    const char *id, *title, *detail, *alias, *tag;
} YuiItem;

typedef struct {
    const char *value, *query;
    bool editable, editing, include_current;
} YuiFilter;

/* Zero-initialize one instance per menu. No global focus, allocation or clock.
   Only indexes into the current projection are retained. */
typedef struct {
    int count, cursor, checked, pressed, first, page;
    uint32_t revision;
    bool open;
} YuiChoice;

typedef enum {
    YUI_UP,
    YUI_DOWN,
    YUI_PAGE_UP,
    YUI_PAGE_DOWN,
    YUI_HOME,
    YUI_END,
    YUI_ENTER,
    YUI_ESCAPE,
    YUI_TAB,
    YUI_DISMISS,
    YUI_TOGGLE,
    YUI_HOVER,
    YUI_PRESS,
    YUI_RELEASE,
    YUI_CAPTURE_LOST,
    YUI_ACTIVATE,
    YUI_SCROLL
} YuiAction;

typedef struct {
    YuiAction action;
    int row;           /* Filtered index, or new first row for YUI_SCROLL. */
    uint32_t revision; /* 0 for synchronous events, otherwise the displayed revision. */
} YuiEvent;

typedef enum {
    YUI_PASS, /* Host keeps the event. Tab also closes the popup. */
    YUI_CONSUME,
    YUI_REQUEST_OPEN,
    YUI_COMMIT,
    YUI_REVERT,
    YUI_CLOSE
} YuiResult;

enum { YUI_CUSTOM = -1 };

/** Search for a UTF-8 substring, folding ASCII letters only.
 * @param text Haystack, possibly NULL.
 * @param query Substring, possibly NULL.
 * @return True on a match or an empty query.
 */
bool yui_matches(const char *text, const char *query);

/** Build and open a filtered projection. Cancel any old press and advance the revision.
 * @param state Per-menu state, initially zeroed.
 * @param items Borrowed catalog with unique non-NULL IDs. Empty IDs are valid.
 * @param count Number of catalog entries.
 * @param filter Committed value, query and edit policy.
 * @param map Output array mapping projection indices to catalog indices. YUI_CUSTOM denotes the query
 *     or retained custom value.
 * @param capacity Number of integers available, at least count + 1.
 * @return True on success, even with no matches. On failure both state and map are unchanged.
 */
bool yui_choice_filter(YuiChoice *state, const YuiItem *items, int count, YuiFilter filter, int *map,
                       int capacity);

/** Recompute the visible range and reveal the cursor.
 * @param state Filtered choice state.
 * @param rows Number of visible rows, at least one after clamping.
 */
void yui_choice_page(YuiChoice *state, int rows);

/** Apply one discrete menu action to the current projection.
 * @param state Mutable per-menu state.
 * @param event Action with projection index and optional revision. A stale revision is ignored.
 * @return On YUI_COMMIT read map[state->cursor] before refiltering. On YUI_REVERT restore the host
 *     snapshot. Only YUI_PASS may propagate.
 */
YuiResult yui_choice_event(YuiChoice *state, YuiEvent event);

#ifdef __cplusplus
}
#endif
#endif
