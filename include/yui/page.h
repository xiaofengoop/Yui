#ifndef YUI_PAGE_H
#define YUI_PAGE_H
#include "ui.h"
#ifdef __cplusplus
extern "C" {
#endif

/* A template is a static list of siblings. Host and state predicates are
   application bits. The host may attach a native peer to each emitted spec,
   or pass the spec straight to yui_add. No window handles or heap ownership. */
typedef struct {
    YuiSpec spec;
    uint64_t require, exclude;
    const char *icon, *shortcut, *keywords;
} YuiSlot;
typedef struct {
    YuiSpec root;
    const YuiSlot *slots;
    int count;
} YuiPage;
/** Consume one visible template entry.
 * @param host Visitor context.
 * @param slot Bound slot valid for this call only.
 * @return True to continue, false to stop traversal.
 */
typedef bool (*YuiEmit)(void *host, const YuiSlot *slot);
#define YUI_SLOTS(array) (array), (int)(sizeof(array) / sizeof((array)[0]))

/** Visit visible siblings in order, omitting redundant separators.
 * @param page Borrowed template and root defaults.
 * @param state Application bits evaluated against require and exclude.
 * @param emit Called with a temporary bound slot. Returning false stops traversal.
 * @param host Opaque callback context.
 * @return True for complete traversal, including a hidden page. False on bad input or early stop.
 */
bool yui_page_visit(const YuiPage *page, uint64_t state, YuiEmit emit, void *host);

/** Look up a visible bound slot.
 * @param page Page template.
 * @param state Application visibility bits.
 * @param name Exact nonempty slot name.
 * @param result Receives a shallow copy on success. Pointers remain owned by the template owner.
 * @return True if a match was copied.
 */
bool yui_page_get(const YuiPage *page, uint64_t state, const char *name, YuiSlot *result);

/** Translate a native peer's discrete action without editing its data.
 * @param current Current bound specification.
 * @param event Activation, key or field text event with matching ID and revision.
 * @return Signal for the host. Mismatches are unhandled. Native editors own selection and
 *     composition.
 */
YuiSignal yui_dispatch(const YuiSpec *current, YuiInput event);

/** Get the portable spelling of an action.
 * @param intent Intent to describe.
 * @return Static name, empty when unknown.
 */
const char *yui_intent_name(YuiIntent intent);

/** Translate a case-sensitive key name such as ArrowLeft or a literal space.
 * @param name NUL-terminated key name or NULL.
 * @return Logical key or YUI_KEY_NONE.
 */
YuiKey yui_key(const char *name);
#ifdef __cplusplus
}
#endif
#endif
