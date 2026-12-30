/* Cross-frame tests. Keep inputs and geometry deterministic for all hosts. */
#include "yui/ui.h"
#include <stdio.h>
#include <string.h>

static int failures;
#define EXPECT(x)                                                                                        \
    do {                                                                                                 \
        if (!(x)) {                                                                                      \
            fprintf(stderr, "line %d: %s\n", __LINE__, #x);                                              \
            ++failures;                                                                                  \
        }                                                                                                \
    } while (0)

static YuiSignal key(Yui *ui, YuiKey k) {
    return yui_feed(ui, (YuiInput){.type = YUI_INPUT_KEY, .key = k});
}
static void horizontal(void) {
    Yui ui = {0};
    YuiNode nodes[2];
    int offset = 80, limit = -1;
    for (int count = 1; count >= 0; --count) {
        yui_begin(&ui, nodes, 2, (YuiRect){0, 0, 200, 50}, (YuiRenderer){0});
        int list = yui_add(&ui, YUI_ROOT,
                           (YuiSpec){.id = 1,
                                     .kind = YUI_LIST,
                                     .flags = YUI_HORIZONTAL,
                                     .scroll = &offset,
                                     .follow_end = &limit});
        if (count) yui_add(&ui, list, (YuiSpec){.id = 2, .kind = YUI_ITEM, .box = {.w = 800}});
        EXPECT(yui_end(&ui));
        if (count) {
            EXPECT(yui_focus(&ui, 1));
            EXPECT(key(&ui, YUI_KEY_LEFT).value == 44);
            EXPECT(key(&ui, YUI_KEY_RIGHT).value == 80);
            EXPECT(key(&ui, YUI_KEY_PAGE_DOWN).value == 280);
            EXPECT(key(&ui, YUI_KEY_PAGE_UP).value == 80);
        } else {
            EXPECT(offset == 0 && limit == 0);
        }
    }
}

static void locked_choice(void) {
    const YuiItem items[] = {{.id = "first"}, {.id = "second"}};
    int map[3];
    YuiOptions o = {.items = items, .count = 2, .map = map, .capacity = 3};
    Yui ui = {0};
    YuiNode node;
    for (int locked = 0; locked <= 1; ++locked) {
        yui_begin(&ui, &node, 1, (YuiRect){0, 0, 220, 160}, (YuiRenderer){0});
        yui_add(&ui, YUI_ROOT,
                (YuiSpec){.id = 2,
                          .kind = YUI_CHOICE,
                          .options = &o,
                          .box = {.h = 36},
                          .flags = locked ? YUI_READ_ONLY : 0});
        EXPECT(yui_end(&ui));
        if (!locked) {
            EXPECT(yui_focus(&ui, 2));
            EXPECT(key(&ui, YUI_KEY_ENTER).handled && ui.expanded == 2);
            EXPECT(key(&ui, YUI_KEY_DOWN).handled && o.state.cursor == 1);
        } else {
            EXPECT(!ui.expanded && !o.state.open);
            EXPECT(key(&ui, YUI_KEY_ENTER).intent == YUI_HANDLED);
        }
    }
}
static void cancelled_frame(void) {
    Yui ui = {0};
    YuiNode node;
    char buf[16] = "";
    YuiEdit edit;
    EXPECT(yui_edit_init(&edit, buf, sizeof buf));
    uint32_t token = 0;
    for (int i = 0; i < 3; ++i) {
        yui_begin(&ui, &node, 1, (YuiRect){0, 0, 200, 40}, (YuiRenderer){0});
        yui_add(&ui, YUI_ROOT, (YuiSpec){.id = 1, .kind = YUI_FIELD, .edit = &edit});
        if (i == 1) {
            EXPECT(yui_add(&ui, YUI_ROOT, (YuiSpec){.id = 2, .kind = YUI_BUTTON}) < 0);
            EXPECT(!yui_end(&ui));
            EXPECT(!yui_captured(&ui));
            continue;
        }
        EXPECT(yui_end(&ui));
        EXPECT(yui_focus(&ui, 1));
        if (!i) {
            token = yui_editor_token(&ui);
            EXPECT(token != 0);
            EXPECT(yui_feed(&ui, (YuiInput){.type = YUI_INPUT_DOWN, .x = 30, .y = 15}).handled);
        } else {
            EXPECT(!yui_captured(&ui));
            EXPECT(yui_editor_token(&ui) != token);
            EXPECT(yui_feed(&ui, (YuiInput){.type = YUI_INPUT_TEXT, .editor = token, .text = "old"})
                       .handled);
            EXPECT(!buf[0]);
        }
    }
}
static void tiny_popup(void) {
    YuiPlacement p = {
        .viewport = {0, 0, 180, 180}, .field = {5, 5, 6, 40}, .inset = 6, .row_height = 32, .limit = 6};
    YuiPopup popup = yui_popup_place(p, 2);
    EXPECT(!popup.page || popup.list.w > 0);
}
static void overlapping_text(void) {
    char data[24] = "abcdefghijk";
    YuiEdit edit;
    EXPECT(yui_edit_init(&edit, data + 3, sizeof data - 3));
    yui_edit_selection(&edit, 0, 0);
    EXPECT(!yui_edit_text(&edit, data, 5, 0));
    EXPECT(!strcmp(data, "abcdefghijk") && edit.version == 1);
}
int main(void) {
    overlapping_text();
    horizontal();
    locked_choice();
    cancelled_frame();
    tiny_popup();
    return failures ? 1 : 0;
}
