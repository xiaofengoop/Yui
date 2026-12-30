#ifndef YUI_EDIT_H
#define YUI_EDIT_H
#include "behavior.h"
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Positions are byte offsets, always at UTF-8 code point boundaries. The caller
   owns the NUL-terminated buffer. Failed edits are transactional. Native text
   hosts may use their system editor and only consume yui_key_intent. */
typedef struct {
    char *data;
    size_t capacity, length, anchor, caret;
    int pan, line;
    uint32_t version;
} YuiEdit;

/** Validate a byte range as UTF-8 without embedded NULs.
 * @param text Readable bytes, or NULL for an empty range.
 * @param bytes Exact byte count excluding any terminator.
 * @return True for complete Unicode scalar values, including an empty range.
 */
bool yui_utf8(const char *text, size_t bytes);

/** Bind an editor to existing UTF-8 text and place its caret at the end.
 * @param edit Output editor, unchanged on failure.
 * @param buffer Caller-owned writable NUL-terminated storage, borrowed until reset.
 * @param capacity Total bytes including the terminator, at most INT32_MAX.
 * @return False for invalid storage, missing NUL or malformed UTF-8.
 */
bool yui_edit_init(YuiEdit *edit, char *buffer, size_t capacity);

/** Set selection ends, snapping backward to code point boundaries.
 * @param edit Initialized editor.
 * @param anchor Fixed byte offset, clamped to length.
 * @param caret Moving byte offset, clamped to length.
 */
void yui_edit_selection(YuiEdit *edit, size_t anchor, size_t caret);

/** Copy a selection without splitting characters.
 * @param edit Initialized editor.
 * @param destination Non-overlapping output, or NULL for a size query.
 * @param capacity Destination bytes including NUL. Too little space yields an empty string when
 *     possible.
 * @param flags Field flags. YUI_SECRET suppresses copying.
 * @return Required bytes excluding NUL, or zero for empty, invalid or secret text.
 */
size_t yui_edit_copy(const YuiEdit *edit, char *destination, size_t capacity, unsigned flags);

/** Replace the selection atomically and advance the caret.
 * @param edit Initialized editor with writable storage.
 * @param utf8 Separate UTF-8 slice. NULL with zero bytes deletes a selection.
 * @param bytes Slice length in bytes excluding NUL.
 * @param flags Field flags. Only multiline fields accept LF and tab.
 * @return True on replacement. Invalid input, blocked edits, no operation or insufficient space leave
 *     state unchanged.
 */
bool yui_edit_text(YuiEdit *edit, const char *utf8, size_t bytes, unsigned flags);

/** Apply movement, selection, Backspace or Delete.
 * @param edit Initialized editor.
 * @param key Logical key. Use yui_edit_text for committed characters.
 * @param modifiers Key modifier bits, including Shift for selection.
 * @param flags Field flags controlling visibility, editing and multiline movement.
 * @return True when handled, including movement at a boundary. False for unsupported keys or failed
 *     deletion.
 */
bool yui_edit_key(YuiEdit *edit, YuiKey key, unsigned modifiers, unsigned flags);
#ifdef __cplusplus
}
#endif
#endif
