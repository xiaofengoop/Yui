#include "yui/pointer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks;
#define CHECK(x)                                                                                         \
    do {                                                                                                 \
        ++checks;                                                                                        \
        if (!(x)) {                                                                                      \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x);                                      \
            exit(1);                                                                                     \
        }                                                                                                \
    } while (0)
#define EVENT(a, r) yui_choice_event(&s, (YuiEvent){a, r, s.revision})
static const YuiItem items[] = {{"", "默认", NULL, NULL, NULL},
                                {"mountain", "云山", "Highlands", NULL, "推荐"},
                                {"meadow", "青松草地", "Pine", NULL, NULL},
                                {"priority", "Fast", "priority", "Fast", NULL},
                                {"ocean", "海岸", NULL, NULL, NULL}};

static void behavior(void) {
    int map[6];
    YuiChoice s = {0}, another = {0};
    YuiFilter f = {"ocean", "", false, false, false};
    CHECK(!yui_choice_filter(&s, items, 5, f, map, 5));
    CHECK(!s.revision);
    CHECK(EVENT(YUI_DOWN, 0) == YUI_REQUEST_OPEN);
    CHECK(EVENT(YUI_ENTER, 0) == YUI_PASS);
    CHECK(yui_choice_filter(&s, items, 5, f, map, 6));
    yui_choice_page(&s, 3);
    CHECK(s.count == 5 && s.cursor == 4 && s.checked == 4 && s.first == 2);
    CHECK(EVENT(YUI_DOWN, 0) == YUI_CONSUME && s.cursor == 0 && !s.first);
    CHECK(EVENT(YUI_UP, 0) == YUI_CONSUME && s.cursor == 4 && s.first == 2);
    CHECK(EVENT(YUI_PAGE_UP, 0) == YUI_CONSUME && s.cursor == 1 && s.first == 1);
    CHECK(EVENT(YUI_PAGE_DOWN, 0) == YUI_CONSUME && s.cursor == 4);
    CHECK(EVENT(YUI_HOME, 0) == YUI_CONSUME && s.cursor == 0);
    CHECK(EVENT(YUI_END, 0) == YUI_CONSUME && s.cursor == 4);
    CHECK(EVENT(YUI_PRESS, 2) == YUI_CONSUME && s.pressed == 2);
    CHECK(EVENT(YUI_HOVER, 3) == YUI_CONSUME && s.cursor == 2);
    CHECK(EVENT(YUI_RELEASE, 3) == YUI_CONSUME && s.open);
    CHECK(EVENT(YUI_PRESS, 3) == YUI_CONSUME);
    CHECK(EVENT(YUI_SCROLL, 1) == YUI_CONSUME);
    CHECK(EVENT(YUI_RELEASE, 3) == YUI_CONSUME && s.open);
    CHECK(EVENT(YUI_PRESS, 1) == YUI_CONSUME);
    uint32_t rev = s.revision;
    f.query = "青松";
    CHECK(yui_choice_filter(&s, items, 5, f, map, 6));
    CHECK(s.count == 1 && map[0] == 2 && s.checked == -1 && s.pressed < 0);
    CHECK(yui_choice_event(&s, (YuiEvent){YUI_ACTIVATE, 0, rev}) == YUI_PASS && s.open);
    CHECK(EVENT(YUI_RELEASE, 0) == YUI_CONSUME && s.open);
    CHECK(EVENT(YUI_ACTIVATE, -1) == YUI_PASS);
    CHECK(EVENT(YUI_ENTER, 0) == YUI_COMMIT && !s.open && map[s.cursor] == 2);
    f.query = "hIgH";
    CHECK(yui_choice_filter(&s, items, 5, f, map, 6) && map[0] == 1 && s.count == 1);
    CHECK(EVENT(YUI_TAB, 0) == YUI_PASS && !s.open);
    f.query = "fast";
    f.editing = f.editable = true;
    CHECK(yui_choice_filter(&s, items, 5, f, map, 6) && map[0] == 3 && s.count == 1);
    CHECK(EVENT(YUI_ESCAPE, 0) == YUI_REVERT && !s.open);
    f.query = "pine";
    CHECK(yui_choice_filter(&s, items, 5, f, map, 6));
    CHECK(s.count == 2 && map[0] == 2 && map[1] == YUI_CUSTOM);
    CHECK(EVENT(YUI_PRESS, 1) == YUI_CONSUME);
    CHECK(EVENT(YUI_RELEASE, 1) == YUI_COMMIT && s.cursor == 1);
    f.query = "custom";
    CHECK(yui_choice_filter(&s, NULL, 0, f, map, 1) && s.count == 1 && *map == YUI_CUSTOM);
    f.editable = false;
    CHECK(yui_choice_filter(&another, items, 5, f, map, 6) && another.count == 0);
    CHECK(another.cursor == -1 && another.checked == -1);
    CHECK(yui_choice_event(&another, (YuiEvent){YUI_ENTER, 0, 0}) == YUI_CLOSE);
    CHECK(s.open && s.cursor == 0);
    CHECK(yui_choice_filter(&s, NULL, 0, f, map, 1));
    CHECK(EVENT(YUI_DOWN, 0) == YUI_CONSUME && s.cursor == -1);
    CHECK(EVENT(YUI_PAGE_DOWN, 0) == YUI_CONSUME && s.cursor == -1);
    CHECK(EVENT(YUI_TOGGLE, 0) == YUI_CLOSE && !s.open);
    CHECK(!yui_matches(NULL, "x") && yui_matches("🌿青松", "青松") && !yui_matches("a", "abc"));
}

typedef struct {
    YuiRect clip;
    int emitted, selected, rows;
    uint32_t accent;
} Capture;
static void collect(void *ctx, const YuiDraw *op) {
    Capture *c = ctx;
    ++c->emitted;
    YuiRect r = op->box;
    CHECK(r.w > 0 && r.h > 0);
    CHECK(yui_contains(c->clip, r.x, r.y) && yui_contains(c->clip, r.x + r.w - 1, r.y + r.h - 1));
    if (op->shape == YUI_CHECK) {
        ++c->selected;
        c->accent = op->color;
    }
    if (op->shape == YUI_TEXT) CHECK(op->text && *op->text);
}
static YuiItem row(void *ctx, int i) {
    Capture *c = ctx;
    CHECK(i >= 0 && i < 5);
    ++c->rows;
    return items[i];
}
static void layout(void) {
    YuiPlacement p = {.viewport = {10, 20, 620, 570},
                      .field = {442, 350, 176, 40},
                      .avoid = {450, 457, 100, 40},
                      .header_bottom = 74,
                      .caption = 25,
                      .gap = 6,
                      .inset = 6,
                      .row_height = 54,
                      .min_width = 216,
                      .limit = 4,
                      .align_end = true};
    YuiPopup popup = yui_popup_place(p, 5);
    CHECK(popup.above && popup.panel.x == 402 && popup.page == 4);
    CHECK(popup.panel.y >= p.header_bottom && popup.panel.y + popup.panel.h <= p.field.y - p.caption);
    YuiPlacement desktop = {.viewport = {10, 8, 1092, 742},
                            .field = {325, 335, 462, 40},
                            .avoid = {695, 552, 76, 36},
                            .header_bottom = 213,
                            .caption = 24,
                            .gap = 6,
                            .inset = 6,
                            .row_height = 55,
                            .min_width = 214,
                            .limit = 5,
                            .allow_over_header = true};
    YuiPopup clipped = yui_popup_place(desktop, 3);
    CHECK(!clipped.above && clipped.page == 2 && clipped.panel.y + clipped.panel.h < desktop.avoid.y);
    YuiChoice s = {0};
    int map[6];
    CHECK(yui_choice_filter(&s, items, 5, (YuiFilter){"priority", "", false, false, false}, map, 6));
    yui_choice_page(&s, popup.page);
    CHECK(yui_choice_hit(&s, popup, popup.list.x, popup.list.y) == 0);
    CHECK(yui_choice_hit(&s, popup, popup.list.x, popup.list.y + 54) == 1);
    CHECK(yui_choice_hit(&s, popup, popup.list.x, popup.list.y + popup.list.h) == -1);
    CHECK(yui_choice_hit(&s, popup, popup.panel.x, popup.panel.y) == -1);
    Capture c = {.clip = popup.panel};
    YuiPalette palette = *yui_default_palette();
    palette.accent = 0x234abc;
    YuiPainter paint = {collect, &c, &palette};
    YuiChoice before = s;
    yui_draw_choice_list(paint, &s, popup, row, &c, "空");
    CHECK(c.rows == 4 && c.selected == 1 && c.accent == palette.accent);
    CHECK(memcmp(&before, &s, sizeof(s)) == 0);
    c.clip = p.field;
    yui_draw_choice_field(paint, p.field, NULL, "选择", true, true);
    for (int h = 100; h < 944; h += 43) {
        p.viewport.h = h;
        for (int y = 26; y < h - 24; y += 16) {
            p.field.y = y;
            for (int n = 0; n <= 25; ++n) {
                popup = yui_popup_place(p, n);
                YuiRect panel = popup.panel;
                CHECK(yui_contains(p.viewport, panel.x, panel.y));
                CHECK(yui_contains(p.viewport, panel.x + panel.w - 1, panel.y + panel.h - 1));
                CHECK(popup.page >= 1 && popup.page <= 4 && popup.list.h == popup.page * p.row_height);
            }
        }
    }
    p.viewport.h = 0;
    CHECK(!yui_popup_place(p, 1).page);
}

static void input_ownership(void) {
    YuiChoice s = {0};
    YuiGesture gesture = {0};
    YuiPlacement spec = {.viewport = {0, 0, 440, 450},
                         .field = {40, 30, 320, 40},
                         .gap = 6,
                         .inset = 6,
                         .row_height = 44,
                         .limit = 3};
    YuiPopup popup = yui_popup_place(spec, 5);
    int map[6];
    YuiFilter filter = {"mountain", "", false, false, false};
#define POINTER(type, x, y, delta)                                                                       \
    yui_choice_pointer(&s, &gesture, spec.field, popup, (YuiPointer){type, x, y, delta})
    CHECK(POINTER(YUI_DOWN_AT, 5, 5, 0) == YUI_PASS);
    CHECK(POINTER(YUI_UP_AT, 5, 5, 0) == YUI_PASS);
    CHECK(POINTER(YUI_DOWN_AT, 42, 35, 0) == YUI_CONSUME);
    CHECK(POINTER(YUI_UP_AT, 42, 35, 0) == YUI_REQUEST_OPEN);
    CHECK(yui_choice_filter(&s, items, 5, filter, map, 6));
    yui_choice_page(&s, popup.page);
    CHECK(POINTER(YUI_DOWN_AT, 10, 10, 0) == YUI_CLOSE && !s.open);
    CHECK(POINTER(YUI_UP_AT, 10, 10, 0) == YUI_CONSUME);
    CHECK(POINTER(YUI_DOWN_AT, 10, 10, 0) == YUI_PASS);
    CHECK(yui_choice_filter(&s, items, 5, filter, map, 6));
    int x = popup.list.x + 2, y = popup.list.y + 64;
    CHECK(POINTER(YUI_DOWN_AT, x, y, 0) == YUI_CONSUME);
    CHECK(POINTER(YUI_MOVE, x, y - 52, 0) == YUI_CONSUME && s.first == 1);
    CHECK(POINTER(YUI_UP_AT, x, y - 52, 0) == YUI_CONSUME && s.open);
    CHECK(POINTER(YUI_WHEEL, x, y, -4) == YUI_CONSUME && !s.first);
    YuiRect thumb = yui_scroll_thumb(&s, popup);
    CHECK(thumb.h > 0 && thumb.h < popup.list.h);
    CHECK(yui_choice_hit(&s, popup, thumb.x, thumb.y) == -1);
    CHECK(POINTER(YUI_DOWN_AT, thumb.x, thumb.y, 0) == YUI_CONSUME && s.pressed == -1);
    CHECK(POINTER(YUI_MOVE, thumb.x, thumb.y + 70, 0) == YUI_CONSUME && s.first == 2);
    CHECK(POINTER(YUI_UP_AT, thumb.x, thumb.y + 70, 0) == YUI_CONSUME && s.open);
    CHECK(POINTER(YUI_DOWN_AT, thumb.x, thumb.y, 0) == YUI_CONSUME && s.first == 0);
    CHECK(POINTER(YUI_UP_AT, thumb.x, thumb.y, 0) == YUI_CONSUME && s.open);
    /* Same landing point, with every intermediate move coalesced. */
    CHECK(POINTER(YUI_DOWN_AT, thumb.x, thumb.y, 0) == YUI_CONSUME);
    CHECK(POINTER(YUI_UP_AT, thumb.x, thumb.y + 70, 0) == YUI_CONSUME && s.first == 2);
    CHECK(POINTER(YUI_DOWN_AT, x, y, 0) == YUI_CONSUME);
    CHECK(POINTER(YUI_UP_AT, x, y + 52, 0) == YUI_CONSUME && s.first == 1 && s.open);
    CHECK(POINTER(YUI_DOWN_AT, x, y, 0) == YUI_CONSUME);
    CHECK(POINTER(YUI_WHEEL, x, y, -1) == YUI_CONSUME && !s.first);
    CHECK(POINTER(YUI_UP_AT, x, y - 80, 0) == YUI_CONSUME && !s.first && s.open);
    CHECK(POINTER(YUI_DOWN_AT, thumb.x, thumb.y, 0) == YUI_CONSUME);
    CHECK(POINTER(YUI_LOST, x, y, 0) == YUI_CONSUME);
    CHECK(POINTER(YUI_UP_AT, thumb.x, thumb.y + 70, 0) == YUI_PASS && !s.first);
    CHECK(POINTER(YUI_DOWN_AT, x, y, 0) == YUI_CONSUME);
    CHECK(yui_choice_filter(&s, items, 5, filter, map, 6));
    CHECK(POINTER(YUI_UP_AT, x, y, 0) == YUI_CONSUME && s.open);
    CHECK(POINTER(YUI_DOWN_AT, x, y, 0) == YUI_CONSUME);
    CHECK(POINTER(YUI_LOST, x, y, 0) == YUI_CONSUME && s.pressed == -1);
    CHECK(POINTER(YUI_DOWN_AT, x, y, 0) == YUI_CONSUME);
    CHECK(POINTER(YUI_UP_AT, x, y, 0) == YUI_COMMIT && s.cursor == 1 && !s.open);
#undef POINTER
}

int main(void) {
    behavior();
    layout();
    input_ownership();
    printf("Yui choice: %d checks\n", checks);
    return 0;
}
