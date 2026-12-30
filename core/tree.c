#include "internal.h"
#include <string.h>

static bool bounded(YuiRect r) {
    return r.x == yu_coord(r.x) && r.y == yu_coord(r.y) && r.w >= 0 && r.w <= 16777216 && r.h >= 0 &&
           r.h <= 16777216;
}
int yu_index(const Yui *ui, YuiId id) {
    if (!ui || !id || !ui->valid) return -1;
    for (int i = 0; i < ui->count; i++)
        if (ui->nodes[i].spec.id == id) return i;
    return -1;
}
const YuiNode *yui_find(const Yui *ui, YuiId id) {
    int i = yu_index(ui, id);
    return i < 0 ? NULL : &ui->nodes[i];
}
bool yu_inside(const Yui *ui, int i, int scope) {
    if (scope < 0) return true;
    for (; i >= 0; i = ui->nodes[i].parent)
        if (i == scope) return true;
    return false;
}
bool yu_interactive(const Yui *ui, int i) {
    return i >= 0 && i < ui->count && yu_inside(ui, i, ui->modal) &&
           yui_enabled(yu_target(&ui->nodes[i]));
}
void yui_begin(Yui *ui, YuiNode *nodes, int capacity, YuiRect viewport, YuiRenderer renderer) {
    if (!ui) return;
    ui->nodes = nodes;
    ui->capacity = capacity;
    ui->count = 0;
    ui->modal = -1;
    ui->viewport = viewport;
    ui->renderer = renderer;
    ui->ready = false;
    ui->valid = nodes && capacity > 0 && capacity <= 65536 && bounded(viewport) && viewport.w > 0 &&
                viewport.h > 0;
}
int yui_add(Yui *ui, int parent, YuiSpec s) {
    if (!ui || !ui->valid || ui->ready) return -1;
    int i = ui->count;
    if (!s.id || i >= ui->capacity || (unsigned)s.kind >= YUI_KIND_COUNT || parent < YUI_ROOT ||
        parent >= i || !bounded(s.box) || s.grow < 0 || s.grow > 65535 || s.pad < 0 || s.pad > 65535 ||
        s.gap < 0 || s.gap > 65535 || yu_index(ui, s.id) >= 0 ||
        (s.paragraph &&
         (!s.paragraph->lines || !s.paragraph->text || s.paragraph->count <= 0 ||
          s.paragraph->height <= 0 || s.paragraph->height > 16777216 / s.paragraph->count)) ||
        (s.edit && (!s.edit->data || !s.edit->capacity || s.edit->capacity > INT32_MAX ||
                    s.edit->length >= s.edit->capacity || s.edit->anchor > s.edit->length ||
                    s.edit->caret > s.edit->length)) ||
        (s.options &&
         (s.options->count < 0 || s.options->count > 65535 || !s.options->map ||
          (s.options->count && !s.options->items) || s.options->capacity <= s.options->count))) {
        ui->valid = false;
        return -1;
    }
    YuiNode *n = &ui->nodes[i];
    *n = (YuiNode){.spec = s, .parent = parent, .first = -1, .last = -1, .next = -1};
    if (parent >= 0) {
        YuiNode *p = &ui->nodes[parent];
        n->depth = p->depth + 1;
        if (!yu_container(p->spec.kind) || n->depth > YUI_MAX_DEPTH) {
            ui->valid = false;
            return -1;
        }
        n->inherited = (p->inherited | p->spec.flags) & (YUI_HIDDEN | YUI_INACTIVE);
        if (p->last < 0)
            p->first = i;
        else
            ui->nodes[p->last].next = i;
        p->last = i;
    }
    if ((s.kind == YUI_MODAL || s.kind == YUI_MENU) && !(yu_target(n).flags & YUI_HIDDEN)) ui->modal = i;
    ui->count++;
    return i;
}
static bool visible(const YuiNode *n) {
    return !(yu_target(n).flags & YUI_HIDDEN);
}
static bool flow(const YuiNode *n) {
    return visible(n) && !(n->spec.flags & YUI_FLOATING);
}
static void children(Yui *ui, YuiNode *p) {
    int pad = p->spec.pad;
    YuiRect a = {yu_coord((int64_t)p->rect.x + pad), yu_coord((int64_t)p->rect.y + pad),
                 yu_max(0, p->rect.w - 2 * pad), yu_max(0, p->rect.h - 2 * pad)};
    bool row = p->spec.kind == YUI_ROW || (p->spec.flags & YUI_HORIZONTAL);
    bool stack = p->spec.kind == YUI_GROUP;
    int64_t fixed = 0, weight = 0;
    int count = 0;
    for (int j = p->first; j >= 0; j = ui->nodes[j].next) {
        const YuiNode *n = &ui->nodes[j];
        if (!flow(n)) continue;
        if (count++) fixed += p->spec.gap;
        fixed += row ? n->spec.box.w : n->spec.box.h;
        weight += n->spec.grow;
    }
    int size = row ? a.w : a.h;
    int remaining = yu_clamp(size - fixed, 0, size);
    p->overflow = yu_clamp(fixed - size, 0, 16777216);
    int advance = 0;
    YuiRect content = p->clip;
    if (yu_scroll(p)) {
        /* The ten-pixel thumb hit area must never steal the field's trailing
           button, even with explicit widths or nested horizontal strips. */
        if (p->overflow && p->rect.w >= 12 && p->rect.h >= 12) {
            int space = yu_max(0, 10 - pad);
            if (row)
                a.h = yu_max(0, a.h - space);
            else
                a.w = yu_max(0, a.w - space);
            YuiRect room = p->rect;
            if (row)
                room.h -= 10;
            else
                room.w -= 10;
            content = yui_clip(content, room);
        }
        if (p->spec.follow_end && p->spec.follow_end != p->spec.scroll) {
            int previous = *p->spec.follow_end;
            if (previous >= 0 && *p->spec.scroll == previous) *p->spec.scroll = p->overflow;
            *p->spec.follow_end = p->overflow;
        }
        *p->spec.scroll = yu_clamp(*p->spec.scroll, 0, p->overflow);
        advance = -*p->spec.scroll;
    }
    for (int j = p->first; j >= 0; j = ui->nodes[j].next) {
        YuiNode *n = &ui->nodes[j];
        if (!visible(n)) {
            n->rect = n->clip = (YuiRect){0};
            continue;
        }
        YuiRect r = n->spec.box;
        bool absolute = stack || !flow(n);
        int extra = (!absolute && weight) ? (int)((int64_t)remaining * n->spec.grow / weight) : 0;
        if (!absolute) {
            weight -= n->spec.grow;
            remaining -= extra;
        }
        if (!r.w && (!row || absolute)) r.w = yu_max(0, a.w - r.x);
        if (!r.h && (row || absolute)) r.h = yu_max(0, a.h - r.y);
        r.x = yu_coord((int64_t)a.x + r.x + (!absolute && row ? advance : 0));
        r.y = yu_coord((int64_t)a.y + r.y + (!absolute && !row ? advance : 0));
        if (row)
            r.w = yu_coord((int64_t)r.w + extra);
        else
            r.h = yu_coord((int64_t)r.h + extra);
        if (!absolute) advance = yu_coord((int64_t)advance + (row ? r.w : r.h) + p->spec.gap);
        n->rect = r;
        n->clip = yui_clip(content, r);
    }
}
void yu_arrange(Yui *ui) {
    for (int i = 0; i < ui->count; i++) {
        YuiNode *n = &ui->nodes[i];
        if (!visible(n)) {
            n->rect = n->clip = (YuiRect){0};
            continue;
        }
        if (n->parent < 0) {
            YuiRect r = n->spec.box;
            if (!r.w) r.w = yu_max(0, ui->viewport.w - r.x);
            if (!r.h) r.h = yu_max(0, ui->viewport.h - r.y);
            r.x = yu_coord((int64_t)r.x + ui->viewport.x);
            r.y = yu_coord((int64_t)r.y + ui->viewport.y);
            n->rect = r;
            n->clip = yui_clip(ui->viewport, r);
        }
        if (n->first >= 0 || yu_scroll(n)) children(ui, n);
    }
}
YuiRect yu_thumb(const YuiNode *n) {
    if (!yu_scroll(n) || !n->overflow || n->rect.w < 12 || n->rect.h < 12) return (YuiRect){0};
    bool row = (n->spec.flags & YUI_HORIZONTAL) != 0;
    int size = (row ? n->rect.w : n->rect.h) - 4;
    int length = yu_clamp((int64_t)size * size / (n->overflow + size), yu_min(18, size), size);
    int at = (int)((int64_t)(size - length) * (*n->spec.scroll) / n->overflow);
    return row ? (YuiRect){n->rect.x + 2 + at, n->rect.y + n->rect.h - 6, length, 4}
               : (YuiRect){n->rect.x + n->rect.w - 6, n->rect.y + 2 + at, 4, length};
}
void yu_place_popup(Yui *ui, int i) {
    YuiNode *n = &ui->nodes[i];
    YuiOptions *o = n->spec.options;
    if (!o || n->spec.kind != YUI_CHOICE || (n->spec.flags & YUI_READ_ONLY) || !n->clip.w || !n->clip.h ||
        ui->option_revision != n->spec.revision || o->state.count > o->count ||
        o->state.count > o->capacity || !o->state.open) {
        yu_close_popup(ui);
        return;
    }
    YuiPlacement p = {.viewport = ui->viewport,
                      .field = n->rect,
                      .inset = 5,
                      .gap = 4,
                      .row_height = 36,
                      .min_width = 144,
                      .limit = 7};
    ui->popup = yui_popup_place(p, o->state.count);
    if (!ui->popup.page) {
        yu_close_popup(ui);
        return;
    }
    if (o->state.page != ui->popup.page) yui_choice_page(&o->state, ui->popup.page);
}
void yu_close_popup(Yui *ui) {
    int i = yu_index(ui, ui->expanded);
    if (i >= 0 && ui->nodes[i].spec.options)
        yui_choice_event(&ui->nodes[i].spec.options->state, (YuiEvent){.action = YUI_DISMISS});
    ui->expanded = 0;
    ui->dirty = true;
}
bool yui_focus(Yui *ui, YuiId id) {
    return yu_focus(ui, id, true);
}
bool yu_focus(Yui *ui, YuiId id, bool reveal) {
    if (!ui || !ui->valid || !ui->ready) return false;
    int i = yu_index(ui, id);
    if (id && (!yu_interactive(ui, i) || !yui_focusable(yu_target(&ui->nodes[i])))) return false;
    uint32_t revision = i < 0 ? 0 : ui->nodes[i].spec.revision;
    bool editing = i >= 0 && yu_field(&ui->nodes[i]) && !(ui->nodes[i].spec.flags & YUI_READ_ONLY);
    if (ui->focus != id || ui->focus_revision != revision || editing != (ui->editor != 0)) {
        if (editing && ++ui->editor_serial == 0) ++ui->editor_serial;
        ui->editor = editing ? ui->editor_serial : 0;
        ui->focus_revision = revision;
        memset(ui->composition, 0, sizeof(ui->composition));
        ui->dirty = true;
        if (ui->expanded && ui->expanded != id) yu_close_popup(ui);
    }
    ui->focus = id;
    if (i >= 0 && reveal) {
        for (int j = ui->nodes[i].parent; j >= 0; j = ui->nodes[j].parent) {
            YuiNode *p = &ui->nodes[j];
            if (!yu_scroll(p)) continue;
            YuiRect r = ui->nodes[i].rect;
            bool row = (p->spec.flags & YUI_HORIZONTAL) != 0;
            int lo = row ? r.x - p->rect.x : r.y - p->rect.y;
            int hi = lo + (row ? r.w - p->rect.w : r.h - p->rect.h);
            int delta = lo < 0 ? lo : hi > 0 ? hi : 0;
            if (delta) {
                *p->spec.scroll += delta;
                yu_arrange(ui);
            }
        }
    }
    if (i >= 0 && yu_field(&ui->nodes[i])) yu_edit_reveal(ui, i);
    return true;
}
/* After a failed mount there is no trustworthy event target. Do not read
   the previous frame's borrowed buffers. Keep the serial monotonic so an
   outstanding IME commit cannot match a later editor with the same ID. */
static bool discard_mount(Yui *ui) {
    *ui = (Yui){.editor_serial = ui->editor_serial, .modal = -1, .dirty = true};
    return false;
}
bool yui_end(Yui *ui) {
    if (!ui || ui->ready) return false;
    if (!ui->valid) return discard_mount(ui);
    yu_arrange(ui);
    ui->ready = true;
    /* Build the actual layer stack on each mount. A background sibling
       appended late must not paint on top of a modal or steal its focus. */
    YuiId open[YUI_MAX_LAYERS];
    int depth = 0;
    for (int j = 0; j < ui->count; j++) {
        YuiNode *n = &ui->nodes[j];
        n->layer = n->parent < 0 ? 0 : ui->nodes[n->parent].layer;
        if ((n->spec.kind == YUI_MODAL || n->spec.kind == YUI_MENU) && visible(n)) {
            if (depth >= YUI_MAX_LAYERS) return discard_mount(ui);
            open[depth++] = n->spec.id;
            n->layer = depth;
        }
    }
    YuiId next = ui->focus;
    int same = 0;
    while (same < depth && same < ui->depth && ui->layers[same].id == open[same]) same++;
    while (ui->depth > same) next = ui->layers[--ui->depth].restore;
    while (ui->depth < depth) {
        int layer = ui->depth++;
        ui->layers[layer] = (YuiLayer){open[layer], next};
        next = 0;
    }
    int i = yu_index(ui, next);
    if (!yu_interactive(ui, i) || !yui_focusable(yu_target(&ui->nodes[i]))) next = 0;
    if (depth && !next)
        for (int j = ui->modal; j < ui->count; j++) {
            if (yu_interactive(ui, j) && yui_focusable(yu_target(&ui->nodes[j]))) {
                next = ui->nodes[j].spec.id;
                break;
            }
        }
    int focused = yu_index(ui, next);
    if (next != ui->focus || (ui->editor != 0) != yui_wants_text(ui) ||
        (focused >= 0 && ui->focus_revision != ui->nodes[focused].spec.revision))
        yui_focus(ui, next);
    else if (focused >= 0 && yu_field(&ui->nodes[focused]))
        yu_edit_reveal(ui, focused);
    if (!yu_interactive(ui, yu_index(ui, ui->hover))) ui->hover = 0;
    if (ui->press.owned && !ui->press.id &&
        (ui->modal < 0 || ui->outside_scope != ui->nodes[ui->modal].spec.id ||
         ui->outside_revision != ui->nodes[ui->modal].spec.revision))
        ui->press.drag = true;
    int active = yu_index(ui, ui->press.id);
    if (ui->press.owned && ui->press.id &&
        (!yu_interactive(ui, active) || ui->nodes[active].spec.revision != ui->press.revision))
        ui->press.drag = true;
    if (ui->expanded) {
        int p = yu_index(ui, ui->expanded);
        if (!yu_interactive(ui, p))
            yu_close_popup(ui);
        else
            yu_place_popup(ui, p);
    }
    return true;
}
YuiId yui_hit(const Yui *ui, int x, int y) {
    if (!ui || !ui->ready || !ui->valid) return 0;
    if (ui->expanded && yui_contains(ui->popup.panel, x, y)) return ui->expanded;
    for (int i = ui->count - 1; i >= 0; i--) {
        const YuiNode *n = &ui->nodes[i];
        if (!yu_inside(ui, i, ui->modal) || !yui_contains(n->clip, x, y) ||
            n->spec.flags & YUI_PASS_THROUGH)
            continue;
        if (n->spec.kind == YUI_GROUP || n->spec.kind == YUI_ROW || n->spec.kind == YUI_COLUMN ||
            n->spec.kind == YUI_LABEL || n->spec.kind == YUI_RULE || n->spec.kind == YUI_IMAGE ||
            n->spec.kind == YUI_PROGRESS)
            continue;
        return n->spec.id;
    }
    return 0;
}
bool yui_inspect(const Yui *ui, int i, YuiInfo *info) {
    if (!info || !ui || !ui->ready || !ui->valid || i < 0 || i >= ui->count) return false;
    const YuiNode *n = &ui->nodes[i];
    YuiId id = n->spec.id;
    unsigned flags = yu_target(n).flags;
    unsigned state = (ui->hover == id ? YUI_STYLE_HOVERED : 0) |
                     (ui->press.owned && !ui->press.drag && ui->press.id == id ? YUI_STYLE_PRESSED : 0) |
                     (ui->focus == id ? YUI_STYLE_FOCUSED : 0) |
                     (flags & YUI_MARKED ? YUI_STYLE_SELECTED : 0) |
                     (!yui_enabled(yu_target(n)) ? YUI_STYLE_DISABLED : 0);
    *info = (YuiInfo){id,           n->parent < 0 ? 0 : ui->nodes[n->parent].spec.id,
                      n->spec.kind, n->rect,
                      n->clip,      n->spec.revision,
                      flags,        state,
                      n->layer,     n->layer != ui->depth || (ui->expanded && ui->expanded != id)};
    return true;
}
bool yui_wants_text(const Yui *ui) {
    const YuiNode *n = yui_find(ui, ui ? ui->focus : 0);
    return n && ui->ready && yu_field(n) && !(n->spec.flags & YUI_READ_ONLY);
}
uint32_t yui_editor_token(const Yui *ui) {
    return ui && ui->ready && ui->valid ? ui->editor : 0;
}
bool yui_captured(const Yui *ui) {
    return ui && (ui->press.owned || ui->gesture.target);
}
