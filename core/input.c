#include "internal.h"
#include <string.h>

/* The pointer adapter is also used on its own, without ui.h. */
_Static_assert((int)YUI_INPUT_MOVE == (int)YUI_MOVE && (int)YUI_INPUT_DOWN == (int)YUI_DOWN_AT &&
                   (int)YUI_INPUT_UP == (int)YUI_UP_AT && (int)YUI_INPUT_WHEEL == (int)YUI_WHEEL,
               "Pointer event ordering changed");
static YuiSignal signal_of(YuiIntent intent, YuiId id, int value) {
    return (YuiSignal){intent != YUI_NATIVE, intent, id, value};
}
static YuiSignal none(bool consume) {
    return signal_of(consume ? YUI_HANDLED : YUI_NATIVE, 0, 0);
}
static YuiSignal move_focus(Yui *ui, int direction) {
    int i = yu_index(ui, ui->focus);
    if (i < 0) i = direction < 0 ? 0 : -1;
    for (int k = 0; k < ui->count; k++) {
        i = (i + direction + ui->count) % ui->count;
        if (yui_focus(ui, ui->nodes[i].spec.id)) return none(true);
    }
    return none(ui->modal >= 0);
}
static YuiSignal activation(Yui *ui, int i) {
    if (!yu_interactive(ui, i)) return none(true);
    YuiNode *n = &ui->nodes[i];
    YuiSpec *w = &n->spec;
    YuiIntent intent = yui_activate(yu_target(n));
    if (intent == YUI_CHANGE && w->kind == YUI_CHECKBOX)
        return signal_of(intent, w->id, !(w->flags & YUI_MARKED));
    if (intent == YUI_INVOKE && w->kind == YUI_CHOICE && w->options) {
        if (ui->expanded == w->id) {
            yu_close_popup(ui);
            return none(true);
        }
        YuiOptions *o = w->options;
        const char *value = o->selected >= 0 && o->selected < o->count ? o->items[o->selected].id : NULL;
        if (yui_choice_filter(&o->state, o->items, o->count, (YuiFilter){.value = value}, o->map,
                              o->capacity)) {
            ui->expanded = w->id;
            ui->option_revision = w->revision;
            yu_place_popup(ui, i);
            ui->dirty = true;
        }
        return none(true);
    }
    if (intent == YUI_NATIVE || intent == YUI_HANDLED) return none(true);
    return signal_of(intent, w->id, w->value);
}
static YuiSignal popup_result(Yui *ui, int i, YuiResult r) {
    YuiNode *n = &ui->nodes[i];
    YuiOptions *o = n->spec.options;
    ui->dirty = true;
    if (!o->state.open) ui->expanded = 0;
    if (r == YUI_COMMIT && o->state.cursor >= 0 && o->state.cursor < o->state.count) {
        int selected = o->map[o->state.cursor];
        if (selected >= 0 && selected < o->count) return signal_of(YUI_CHANGE, n->spec.id, selected);
    }
    return none(true);
}
static YuiSignal popup_key(Yui *ui, int i, YuiInput e) {
    YuiOptions *o = ui->nodes[i].spec.options;
    YuiAction act;
    switch (e.key) {
    case YUI_KEY_ENTER:
    case YUI_KEY_SPACE:
        act = YUI_ENTER;
        break;
    case YUI_KEY_ESCAPE:
        act = YUI_ESCAPE;
        break;
    case YUI_KEY_DOWN:
        act = YUI_DOWN;
        break;
    case YUI_KEY_UP:
        act = YUI_UP;
        break;
    case YUI_KEY_HOME:
        act = YUI_HOME;
        break;
    case YUI_KEY_END:
        act = YUI_END;
        break;
    case YUI_KEY_PAGE_UP:
        act = YUI_PAGE_UP;
        break;
    case YUI_KEY_PAGE_DOWN:
        act = YUI_PAGE_DOWN;
        break;
    case YUI_KEY_TAB:
        yu_close_popup(ui);
        return move_focus(ui, (e.modifiers & YUI_SHIFT) ? -1 : 1);
    default:
        return none(true);
    }
    return popup_result(ui, i, yui_choice_event(&o->state, (YuiEvent){.action = act}));
}
static YuiSignal edit_event(Yui *ui, int i, YuiInput e, YuiIntent intent) {
    YuiSpec *w = &ui->nodes[i].spec;
    YuiEdit *t = w->edit;
    uint32_t old = t->version;
    if (e.type == YUI_INPUT_COMPOSE) {
        const char *s = e.text ? e.text : "";
        size_t bytes = strlen(s);
        if (bytes >= sizeof(ui->composition) || !yui_utf8(s, bytes)) return none(true);
        if (!(w->flags & (YUI_SECRET | YUI_READ_ONLY))) memcpy(ui->composition, s, bytes + 1);
    } else if (e.type == YUI_INPUT_TEXT) {
        ui->composition[0] = 0;
        if (e.text && *e.text) yui_edit_text(t, e.text, strlen(e.text), w->flags);
    } else if (intent == YUI_NEWLINE) {
        yui_edit_text(t, "\n", 1, w->flags);
    } else if (intent == YUI_NATIVE || intent == YUI_SELECT_ALL) {
        yui_edit_key(t, e.key, e.modifiers, w->flags);
    } else
        return signal_of(intent, w->id, 0);
    yu_edit_reveal(ui, i);
    ui->dirty = true;
    return signal_of(old != t->version ? YUI_CHANGE : YUI_HANDLED, w->id, 0);
}
static YuiSignal adjust(YuiNode *n, int64_t value) {
    YuiSpec *w = &n->spec;
    int v = yu_clamp(value, 0, yu_max(w->limit, 0));
    if (w->flags & YUI_READ_ONLY || v == w->value) return none(true);
    return signal_of(YUI_CHANGE, w->id, v);
}
static YuiSignal slider(YuiNode *n, int x) {
    int width = yu_max(n->rect.w - 16, 1);
    int at = yu_clamp((int64_t)x - n->rect.x - 8, 0, width);
    int step = yu_max(1, n->spec.step);
    int64_t v = ((int64_t)at * yu_max(0, n->spec.limit) + width / 2) / width;
    return adjust(n, at == width ? n->spec.limit : ((v + step / 2) / step) * step);
}
static int scroll_parent(const Yui *ui, int i) {
    for (; i >= 0; i = ui->nodes[i].parent) {
        if (!yu_inside(ui, i, ui->modal)) break;
        if (yu_scroll(&ui->nodes[i]) && ui->nodes[i].overflow && yu_interactive(ui, i)) return i;
    }
    return -1;
}
static YuiSignal scroll_to(Yui *ui, int i, int64_t position) {
    YuiNode *n = &ui->nodes[i];
    *n->spec.scroll = yu_clamp(position, 0, n->overflow);
    yu_arrange(ui);
    ui->dirty = true;
    return signal_of(YUI_ADJUST, n->spec.id, *n->spec.scroll);
}
static YuiSignal key(Yui *ui, YuiInput e) {
    int i = yu_index(ui, ui->focus);
    bool modal = ui->modal >= 0;
    if (e.modifiers & (YUI_COMPOSING | YUI_ALT))
        return none((e.modifiers & YUI_COMPOSING) != 0 && yui_wants_text(ui));
    if (e.type == YUI_INPUT_TEXT || e.type == YUI_INPUT_COMPOSE)
        return yu_interactive(ui, i) && yu_field(&ui->nodes[i]) ? edit_event(ui, i, e, YUI_NATIVE)
                                                                : none(modal || ui->expanded);
    if (e.key == YUI_KEY_ESCAPE && ui->composition[0]) {
        ui->composition[0] = 0;
        if (i >= 0 && yu_field(&ui->nodes[i])) yu_edit_reveal(ui, i);
        ui->dirty = true;
        return none(true);
    }
    int popup = yu_index(ui, ui->expanded);
    if (popup >= 0) return popup_key(ui, popup, e);
    if (e.key == YUI_KEY_TAB) return move_focus(ui, e.modifiers & YUI_SHIFT ? -1 : 1);
    if (e.key == YUI_KEY_ESCAPE) {
        if (e.modifiers & YUI_REPEAT) return none(modal || i >= 0);
        if (modal) return signal_of(YUI_CANCEL, ui->nodes[ui->modal].spec.id, 0);
        if (i >= 0) {
            yui_focus(ui, 0);
            return none(true);
        }
    }
    if (!yu_interactive(ui, i)) return none(modal);
    YuiNode *n = &ui->nodes[i];
    YuiIntent intent = yui_key_intent(yu_target(n), e.key, e.modifiers);
    if (intent == YUI_INVOKE || intent == YUI_CHANGE) return activation(ui, i);
    if (intent == YUI_ACCEPT)
        for (int j = 0; j < ui->count; j++) {
            if (yu_interactive(ui, j) && (ui->nodes[j].spec.flags & YUI_DEFAULT))
                return activation(ui, j);
        }
    if (yu_field(n)) return edit_event(ui, i, e, intent);
    if (intent == YUI_ADJUST) {
        if (n->spec.kind == YUI_CHOICE) return activation(ui, i);
        if (n->spec.kind == YUI_SLIDER) {
            if (e.key == YUI_KEY_HOME) return adjust(n, 0);
            if (e.key == YUI_KEY_END) return adjust(n, n->spec.limit);
            int dir =
                (e.key == YUI_KEY_LEFT || e.key == YUI_KEY_DOWN || e.key == YUI_KEY_PAGE_DOWN) ? -1 : 1;
            int64_t step = yu_max(1, n->spec.step);
            if (e.key == YUI_KEY_PAGE_UP || e.key == YUI_KEY_PAGE_DOWN) step *= 10;
            return adjust(n, n->spec.value + dir * step);
        }
        if (yu_scroll(n)) {
            int extent = (n->spec.flags & YUI_HORIZONTAL) ? n->rect.w : n->rect.h;
            int delta = (e.key == YUI_KEY_PAGE_UP || e.key == YUI_KEY_PAGE_DOWN) ? extent : 36;
            if (e.key == YUI_KEY_HOME) return scroll_to(ui, i, 0);
            if (e.key == YUI_KEY_END) return scroll_to(ui, i, n->overflow);
            bool back = e.key == YUI_KEY_LEFT || e.key == YUI_KEY_UP || e.key == YUI_KEY_PAGE_UP;
            return scroll_to(ui, i, (int64_t)*n->spec.scroll + (back ? -delta : delta));
        }
        if (n->spec.kind == YUI_TAB_ITEM) {
            int first = -1, last = -1, next = -1;
            bool back = e.key == YUI_KEY_LEFT || e.key == YUI_KEY_UP;
            for (int k = 0; k < ui->count; k++) {
                if (ui->nodes[k].parent != n->parent || ui->nodes[k].spec.kind != YUI_TAB_ITEM ||
                    !yu_interactive(ui, k))
                    continue;
                if (first < 0) first = k;
                last = k;
                if (back && k < i) next = k;
                if (!back && k > i && next < 0) next = k;
            }
            if (e.key == YUI_KEY_HOME)
                next = first;
            else if (e.key == YUI_KEY_END)
                next = last;
            if (next < 0) next = back ? last : first;
            if (next >= 0 && yui_focus(ui, ui->nodes[next].spec.id)) return activation(ui, next);
        }
    }
    return intent == YUI_NATIVE ? none(modal) : signal_of(intent, n->spec.id, 0);
}
static int scroll_track_at(Yui *ui, int i, YuiInput e) {
    int s = scroll_parent(ui, i);
    if (s < 0) return -1;
    YuiNode *n = &ui->nodes[s];
    YuiRect r = n->rect;
    bool row = (n->spec.flags & YUI_HORIZONTAL) != 0;
    if (row ? e.y < r.y + r.h - 10 : e.x < r.x + r.w - 10) return -1;
    return s;
}
static YuiSignal start_pointer(Yui *ui, YuiInput e, int i) {
    if (i < 0 && ui->modal < 0) {
        yui_focus(ui, 0);
        return none(false);
    }
    YuiId id = i >= 0 ? ui->nodes[i].spec.id : 0;
    ui->capture = e.pointer;
    ui->pointer_x = e.x;
    ui->pointer_y = e.y;
    ui->scroll_id = 0;
    ui->thumb = false;
    ui->outside_scope = ui->modal >= 0 ? ui->nodes[ui->modal].spec.id : 0;
    ui->outside_revision = ui->modal >= 0 ? ui->nodes[ui->modal].spec.revision : 0;
    yui_press_begin(&ui->press, id, i < 0 ? 0 : ui->nodes[i].spec.revision, e.x, e.y);
    ui->dirty = true;
    if (!yu_interactive(ui, i)) {
        if (i >= 0) ui->press.drag = true;
        return none(true);
    }
    int s = scroll_track_at(ui, i, e);
    bool track = s >= 0;
    if (!track) s = scroll_parent(ui, i);
    if (s >= 0) {
        YuiNode *list = &ui->nodes[s];
        ui->scroll_id = list->spec.id;
        ui->scroll_start = *list->spec.scroll;
        if (track) {
            ui->press.drag = true;
            ui->thumb = true;
            YuiRect thumb = yu_thumb(list);
            bool row = (list->spec.flags & YUI_HORIZONTAL) != 0;
            int pos = row ? e.x : e.y, at = row ? thumb.x : thumb.y, len = row ? thumb.w : thumb.h;
            if (pos < at || pos >= at + len) {
                int page = row ? list->rect.w : list->rect.h;
                YuiSignal r = scroll_to(ui, s, ui->scroll_start + (pos < at ? -page : page));
                ui->scroll_start = *list->spec.scroll;
                return r;
            }
            return none(true);
        }
    }
    YuiNode *n = &ui->nodes[i];
    /* A partially visible target must stay under the finger until release. */
    if (yui_focusable(yu_target(n))) yu_focus(ui, id, false);
    if (yu_field(n)) {
        size_t at = yu_edit_hit(ui, n, e.x, e.y);
        yui_edit_selection(n->spec.edit, (e.modifiers & YUI_SHIFT) ? n->spec.edit->anchor : at, at);
        yu_edit_reveal(ui, i);
    }
    if (n->spec.kind == YUI_SLIDER) return slider(n, e.x);
    return none(true);
}
static YuiSignal drag(Yui *ui, YuiInput e) {
    ui->pointer_x = e.x;
    ui->pointer_y = e.y;
    if (!ui->press.id || (e.modifiers & YUI_TOUCH)) yui_press_move(&ui->press, e.x, e.y, 6);
    int i = yu_index(ui, ui->press.id);
    if (!yu_interactive(ui, i)) return none(true);
    YuiNode *n = &ui->nodes[i];
    if (n->spec.revision != ui->press.revision) return none(true);
    if (!ui->thumb && n->spec.kind == YUI_SLIDER) return slider(n, e.x);
    if (!ui->thumb && yu_field(n) && !(e.modifiers & YUI_TOUCH)) {
        size_t at = yu_edit_hit(ui, n, e.x, e.y);
        yui_edit_selection(n->spec.edit, n->spec.edit->anchor, at);
        yu_edit_reveal(ui, i);
        return none(true);
    }
    int s = yu_index(ui, ui->scroll_id);
    if (!yu_interactive(ui, s) || !yu_scroll(&ui->nodes[s])) return none(true);
    YuiNode *list = &ui->nodes[s];
    bool row = (list->spec.flags & YUI_HORIZONTAL) != 0;
    int64_t delta = row ? (int64_t)e.x - ui->press.x : (int64_t)e.y - ui->press.y;
    if (ui->thumb) {
        YuiRect thumb = yu_thumb(list);
        int range = (row ? list->rect.w - thumb.w : list->rect.h - thumb.h) - 4;
        if (range > 0) return scroll_to(ui, s, ui->scroll_start + delta * list->overflow / range);
    } else {
        yui_press_move(&ui->press, e.x, e.y, 6);
        if (ui->press.drag) return scroll_to(ui, s, ui->scroll_start - delta);
    }
    return none(true);
}
YuiSignal yui_feed(Yui *ui, YuiInput e) {
    if (!ui) return none(false);
    if (e.type == YUI_INPUT_LOST || e.type == YUI_INPUT_BLUR) {
        bool owned = yui_captured(ui);
        ui->hover = 0;
        ui->scroll_id = 0;
        ui->gesture = (YuiGesture){0};
        yui_press_cancel(&ui->press);
        if (e.type == YUI_INPUT_BLUR) {
            ui->keys = 0;
            ui->focus = 0;
            ui->editor = 0;
            memset(ui->composition, 0, sizeof(ui->composition));
            ui->focus_revision = 0;
            yu_close_popup(ui);
        } else if (ui->expanded) {
            int i = yu_index(ui, ui->expanded);
            if (i >= 0 && ui->nodes[i].spec.options)
                yui_choice_event(&ui->nodes[i].spec.options->state,
                                 (YuiEvent){.action = YUI_CAPTURE_LOST});
        }
        ui->dirty = true;
        return none(owned);
    }
    if (!ui->valid || !ui->ready) return none(true);
    if (e.type == YUI_INPUT_ACTIVATE) {
        if ((ui->expanded && ui->expanded != e.id) || yui_captured(ui)) return none(true);
        int i = yu_index(ui, e.id);
        if (!yu_interactive(ui, i) || (e.revision && e.revision != ui->nodes[i].spec.revision))
            return none(true);
        yui_focus(ui, e.id);
        return activation(ui, i);
    }
    if (e.type >= YUI_INPUT_KEY && e.type <= YUI_INPUT_COMPOSE) {
        if (e.editor && e.editor != yui_editor_token(ui)) return none(true);
        if ((e.type == YUI_INPUT_TEXT || e.type == YUI_INPUT_COMPOSE) &&
            ((e.id && e.id != ui->focus) || (e.revision && e.revision != ui->focus_revision)))
            return none(true);
        uint32_t bit = (unsigned)e.key < 32 ? 1u << (unsigned)e.key : 0;
        if (e.type == YUI_INPUT_KEY_UP) {
            bool had = (ui->keys & bit) != 0;
            ui->keys &= ~bit;
            return none(had);
        }
        YuiSignal r = key(ui, e);
        if (e.type == YUI_INPUT_KEY && r.handled && e.key != YUI_KEY_NONE) ui->keys |= bit;
        return r;
    }
    if (e.type < YUI_INPUT_MOVE || e.type > YUI_INPUT_WHEEL) return none(false);
    bool captured = yui_captured(ui);
    if (captured && e.pointer != ui->capture) return none(true);
    if (captured && e.type == YUI_INPUT_DOWN) return none(true);
    if (ui->gesture.target && !ui->expanded) {
        if (e.type == YUI_INPUT_UP) ui->gesture = (YuiGesture){0};
        return none(true);
    }
    int popup = yu_index(ui, ui->expanded);
    if (popup >= 0 && !ui->press.owned) {
        YuiNode *n = &ui->nodes[popup];
        YuiPointerType type = (YuiPointerType)e.type;
        int amount = e.delta / 36;
        if (!amount && e.delta) amount = e.delta > 0 ? 1 : -1;
        if (type == YUI_DOWN_AT) ui->capture = e.pointer;
        YuiResult r = yui_choice_pointer(&n->spec.options->state, &ui->gesture, n->rect, ui->popup,
                                         (YuiPointer){type, e.x, e.y, amount});
        return popup_result(ui, popup, r);
    }
    YuiId hit = yui_hit(ui, e.x, e.y);
    int i = yu_index(ui, hit);
    if (e.type == YUI_INPUT_WHEEL) {
        if (ui->press.owned) {
            ui->press.drag = true;
            ui->scroll_id = 0;
        }
        int s = scroll_parent(ui, i);
        if (s >= 0) return scroll_to(ui, s, (int64_t)*ui->nodes[s].spec.scroll + e.delta);
        return none(hit || ui->modal >= 0);
    }
    if (e.type == YUI_INPUT_MOVE) {
        if (ui->hover != hit || ui->press.owned) ui->dirty = true;
        ui->hover = hit;
        if (ui->press.owned) return drag(ui, e);
        return none(hit || ui->modal >= 0);
    }
    if (e.type == YUI_INPUT_DOWN) return start_pointer(ui, e, i);
    if (!ui->press.owned) return none(false);
    /* Preserve the final position even if no move message was delivered.
       Do not emit a duplicate slider or scroll signal on an ordinary release. */
    YuiSignal final = none(true);
    if (e.x != ui->pointer_x || e.y != ui->pointer_y) final = drag(ui, e);
    if (!ui->press.id || (e.modifiers & YUI_TOUCH)) yui_press_move(&ui->press, e.x, e.y, 6);
    bool outside = !ui->press.id && !hit && !ui->press.drag;
    bool click = yui_press_end(&ui->press, hit, i < 0 ? 0 : ui->nodes[i].spec.revision);
    ui->dirty = true;
    ui->scroll_id = 0;
    if (final.intent != YUI_HANDLED) return final;
    if (outside && ui->modal >= 0 && ui->outside_scope == ui->nodes[ui->modal].spec.id &&
        (ui->nodes[ui->modal].spec.flags & YUI_DISMISSIBLE))
        return signal_of(YUI_CANCEL, ui->nodes[ui->modal].spec.id, 0);
    if (!click || i < 0 || ui->nodes[i].spec.kind == YUI_SLIDER) return none(true);
    return activation(ui, i);
}
