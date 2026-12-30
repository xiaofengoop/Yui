#include "yui/ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

static unsigned checks;
#define CHECK(c)                                                                                         \
    do {                                                                                                 \
        checks++;                                                                                        \
        if (!(c)) {                                                                                      \
            fprintf(stderr, "ui_test.c:%d %s\n", __LINE__, #c);                                          \
            exit(2);                                                                                     \
        }                                                                                                \
    } while (0)
typedef struct {
    Yui ui;
    YuiNode nodes[65];
    YuiEdit edit;
    char text[64];
    int scroll, modal, draws, choices, images;
    int map[8];
    YuiOptions options;
    unsigned rev;
    bool secret, changed, inspect;
    char visible[256];
    YuiRect preview;
} App;
static const YuiItem options[] = {
    {.id = "open", .title = "打开"}, {.id = "save", .title = "保存"}, {.id = "flip", .title = "翻转"}};
static void paint(void *user, const YuiDraw *cmd) {
    App *a = user;
    const YuiNode *n = yui_find(&a->ui, cmd->owner);
    CHECK(n && cmd->box.w > 0 && cmd->box.h > 0);
    YuiRect r = cmd->clip;
    CHECK(r.h && r.w && yui_contains(a->ui.viewport, r.x, r.y) &&
          yui_contains(a->ui.viewport, r.x + r.w - 1, r.y + r.h - 1));
    if (cmd->owner != a->ui.expanded)
        CHECK(yui_contains(n->clip, r.x, r.y) && yui_contains(n->clip, r.x + r.w - 1, r.y + r.h - 1));
    if (cmd->owner == a->ui.expanded) a->choices++;
    if (cmd->shape == YUI_BITMAP) {
        a->images++;
        CHECK(cmd->image == 42);
    }
    if (a->secret && cmd->owner == 2 && cmd->shape == YUI_TEXT) CHECK(cmd->text[0] == '*');
    if (a->inspect && cmd->owner == 2 && cmd->shape == YUI_TEXT) {
        size_t used = strlen(a->visible);
        CHECK(cmd->text_bytes < sizeof(a->visible) - used);
        memcpy(a->visible + used, cmd->text, cmd->text_bytes);
        a->visible[used + cmd->text_bytes] = 0;
        if (cmd->flags & YUI_DRAW_PREEDIT) a->preview = cmd->box;
    }
    a->draws++;
}
static void init(App *a) {
    memset(a, 0, sizeof *a);
    CHECK(yui_edit_init(&a->edit, a->text, sizeof a->text));
    a->options = (YuiOptions){options, 3, 0, a->map, 8, {0}};
    a->rev = 1;
}
static void build(App *a) {
    Yui *u = &a->ui;
    yui_begin(u, a->nodes, 65, (YuiRect){0, 0, 640, 480}, (YuiRenderer){.host = a, .paint = paint});
    int root = yui_add(
        u, -1, (YuiSpec){.id = 1, .kind = YUI_PANEL, .box = {10, 20, 340, 440}, .pad = 12, .gap = 4});
    yui_add(u, root,
            (YuiSpec){.id = 2,
                      .kind = YUI_FIELD,
                      .box = {0, 0, 0, 40},
                      .flags = YUI_SUBMIT | (a->secret ? YUI_SECRET : 0),
                      .edit = &a->edit,
                      .hint = "输入"});
    int row = yui_add(u, root, (YuiSpec){.id = 3, .kind = YUI_ROW, .box = {0, 0, 0, 36}, .gap = 4});
    yui_add(u, row,
            (YuiSpec){.id = 4,
                      .kind = YUI_BUTTON,
                      .text = "确定",
                      .grow = 1,
                      .flags = YUI_DEFAULT,
                      .revision = a->rev,
                      .style = YUI_BTN_PRIMARY});
    yui_add(u, row,
            (YuiSpec){.id = 5, .kind = YUI_BUTTON, .text = "不可用", .grow = 1, .flags = YUI_INACTIVE});
    yui_add(u, root, (YuiSpec){.id = 6, .kind = YUI_CHECKBOX, .text = "勾选", .box = {0, 0, 0, 36}});
    yui_add(u, root,
            (YuiSpec){.id = 7,
                      .kind = YUI_CHOICE,
                      .box = {0, 0, 0, 36},
                      .options = &a->options,
                      .revision = a->rev});
    yui_add(u, root,
            (YuiSpec){
                .id = 8, .kind = YUI_SLIDER, .box = {0, 0, 0, 24}, .limit = 100, .step = 5, .value = 45});
    yui_add(u, root, (YuiSpec){.id = 9, .kind = YUI_IMAGE, .box = {0, 0, 0, 18}, .image = 42});
    int list = yui_add(u, root, (YuiSpec){.id = 10, .kind = YUI_LIST, .grow = 1, .scroll = &a->scroll});
    for (int i = 0; i < 30; i++)
        yui_add(u, list,
                (YuiSpec){.id = (YuiId)(11 + i), .kind = YUI_ITEM, .box = {0, 0, 0, 28}, .text = "选项"});
    for (int i = 0; i < a->modal; i++) {
        int modal = yui_add(u, -1,
                            (YuiSpec){.id = (YuiId)(41 + i * 2),
                                      .kind = YUI_MODAL,
                                      .box = {120, 120, 350, 240},
                                      .pad = 16,
                                      .flags = YUI_DISMISSIBLE});
        yui_add(u, modal,
                (YuiSpec){
                    .id = (YuiId)(42 + i * 2), .kind = YUI_BUTTON, .box = {0, 0, 0, 40}, .text = "关闭"});
    }
    CHECK(yui_end(u));
}
static YuiSignal key(Yui *u, YuiKey k, unsigned flags) {
    return yui_feed(u, (YuiInput){.type = YUI_INPUT_KEY, .key = k, .modifiers = flags});
}
static YuiSignal pointer(Yui *u, YuiInputType type, int x, int y) {
    return yui_feed(u, (YuiInput){.type = type, .x = x, .y = y});
}
static YuiSignal click(Yui *u, int x, int y) {
    pointer(u, YUI_INPUT_DOWN, x, y);
    return pointer(u, YUI_INPUT_UP, x, y);
}
static void editing(void) {
    YuiEdit t = {0};
    char buf[27] = "", copy[32];
    CHECK(yui_edit_init(&t, buf, sizeof buf));
    CHECK(!yui_utf8("\xc0\x80", 2) && !yui_utf8("\xf0\x90", 2) && !yui_utf8("\xed\xa0\x80", 3));
    CHECK(yui_edit_text(&t, "甲🎋乙", 10, 0) && t.caret == 10);
    CHECK(yui_edit_key(&t, YUI_KEY_LEFT, 0, 0) && t.caret == 7);
    CHECK(yui_edit_key(&t, YUI_KEY_LEFT, YUI_SHIFT, 0) && t.caret == 3);
    CHECK(!yui_edit_copy(&t, copy, sizeof copy, YUI_SECRET) && !copy[0]);
    CHECK(yui_edit_copy(&t, copy, sizeof copy, 0) == 4 && !strcmp(copy, "🎋"));
    CHECK(!yui_edit_text(&t, "\n", 1, 0) && t.length == 10);
    CHECK(yui_edit_text(&t, "中", 3, 0) && !strcmp(buf, "甲中乙"));
    CHECK(!yui_edit_text(&t, "1234567890123456789012345", 25, 0) && t.length == 9);
    yui_edit_selection(&t, 1, 4);
    CHECK(t.anchor == 0 && t.caret == 3);
    CHECK(yui_edit_key(&t, YUI_KEY_DELETE, 0, 0) && !strcmp(buf, "中乙"));
    CHECK(yui_edit_key(&t, YUI_KEY_A, YUI_CONTROL, 0));
    CHECK(yui_edit_text(&t, "云\n茶", 7, YUI_MULTILINE));
    CHECK(yui_edit_key(&t, YUI_KEY_UP, 0, YUI_MULTILINE) && t.caret == 3);
    CHECK(yui_edit_key(&t, YUI_KEY_DOWN, 0, YUI_MULTILINE) && t.caret == 7);
    CHECK(!yui_edit_key(&t, YUI_KEY_BACKSPACE, YUI_COMPOSING, 0));
    CHECK(!yui_edit_key(&t, YUI_KEY_BACKSPACE, 0, YUI_READ_ONLY));
    CHECK(yui_edit_key(&t, YUI_KEY_BACKSPACE, 0, YUI_SECRET) && t.caret == 4 && !buf[5] && !buf[6]);
}
static void composing(void) {
    App a;
    init(&a);
    a.inspect = true;
    build(&a);
    Yui *ui = &a.ui;
    CHECK(yui_focus(ui, 2));
    CHECK(yui_feed(ui, (YuiInput){.type = YUI_INPUT_TEXT, .text = "左旧右"}).handled);
    uint32_t before = a.edit.version;
    for (int reversed = 0; reversed < 2; reversed++) {
        yui_edit_selection(&a.edit, reversed ? 6 : 3, reversed ? 3 : 6);
        CHECK(yui_feed(ui, (YuiInput){.type = YUI_INPUT_COMPOSE, .text = "新山"}).handled);
        a.visible[0] = 0;
        yui_paint(ui);
        CHECK(!strcmp(a.visible, "左新山右") && !strcmp(a.text, "左旧右") && a.edit.version == before);
        CHECK(a.preview.w == 32 && yui_caret_rect(ui).x == a.preview.x + a.preview.w);
        CHECK(key(ui, YUI_KEY_ESCAPE, 0).handled && !ui->composition[0]);
        CHECK(yui_wants_text(ui) && a.edit.version == before);
    }
    yui_edit_selection(&a.edit, 0, 9);
    CHECK(yui_feed(ui, (YuiInput){.type = YUI_INPUT_COMPOSE,
                                  .text = "abcdefghijklmnopqrstuvwxyz0123456789abcdef"})
              .handled);
    CHECK(a.edit.pan > 0 && yui_caret_rect(ui).x < yui_find(ui, 2)->rect.x + yui_find(ui, 2)->rect.w);
    CHECK(yui_feed(ui, (YuiInput){.type = YUI_INPUT_TEXT, .text = "新"}).handled);
    CHECK(!a.edit.pan && !strcmp(a.text, "新") && a.edit.version == before + 1);
}
static void editor_lifetime(void) {
    App a;
    init(&a);
    Yui *ui = &a.ui;
    build(&a);
    CHECK(!yui_editor_token(ui) && yui_focus(ui, 2));
    uint32_t epoch = yui_editor_token(ui);
    CHECK(epoch);
    build(&a);
    CHECK(epoch == yui_editor_token(ui));
    YuiInput old = {.type = YUI_INPUT_TEXT, .editor = epoch, .text = "迟到"};
    CHECK(yui_focus(ui, 4) && !yui_editor_token(ui) && yui_focus(ui, 2));
    CHECK(yui_editor_token(ui) && yui_editor_token(ui) != epoch);
    CHECK(yui_feed(ui, old).handled && !a.edit.length);
    old.type = YUI_INPUT_COMPOSE;
    CHECK(yui_feed(ui, old).handled && !ui->composition[0]);
    epoch = yui_editor_token(ui);
    YuiInput fresh = {.type = YUI_INPUT_COMPOSE, .editor = epoch, .text = "组字"};
    CHECK(yui_feed(ui, fresh).handled && !strcmp(ui->composition, "组字"));
    yui_begin(ui, a.nodes, 2, (YuiRect){0, 0, 300, 200}, (YuiRenderer){0});
    yui_add(
        ui, YUI_ROOT,
        (YuiSpec){.id = 2, .kind = YUI_FIELD, .box = {0, 0, 250, 36}, .edit = &a.edit, .revision = 2});
    CHECK(yui_end(ui) && ui->focus == 2 && epoch != yui_editor_token(ui));
    CHECK(!ui->composition[0]);
    fresh.type = YUI_INPUT_TEXT;
    CHECK(yui_feed(ui, fresh).handled && !a.edit.length);
    fresh.editor = yui_editor_token(ui);
    CHECK(yui_feed(ui, fresh).intent == YUI_CHANGE && !strcmp(a.text, "组字"));
    yui_feed(ui, (YuiInput){.type = YUI_INPUT_BLUR});
    CHECK(!yui_editor_token(ui) && yui_focus(ui, 2));
    CHECK(yui_feed(ui, fresh).handled && !strcmp(a.text, "组字"));
}
static void long_editor(void) {
    App a;
    init(&a);
    a.inspect = true;
    char buffer[4096] = {0};
    const char chunk[] = "甲🎋b";
    for (int i = 0; i < 300; i++) memcpy(buffer + i * (sizeof chunk - 1), chunk, sizeof chunk);
    CHECK(yui_edit_init(&a.edit, buffer, sizeof buffer));
    build(&a);
    CHECK(yui_focus(&a.ui, 2));
    CHECK(yui_feed(&a.ui, (YuiInput){.type = YUI_INPUT_TEXT, .text = "末尾"}).intent == YUI_CHANGE);
    yui_paint(&a.ui);
    CHECK(a.edit.pan > 10000 && yui_utf8(a.visible, strlen(a.visible)) && strstr(a.visible, "末尾"));
    int x = yui_caret_rect(&a.ui).x;
    CHECK(x > 200 && x < yui_find(&a.ui, 2)->rect.x + yui_find(&a.ui, 2)->rect.w);
    CHECK(yui_feed(&a.ui, (YuiInput){.type = YUI_INPUT_COMPOSE, .text = "输入法"}).handled);
    a.visible[0] = 0;
    yui_paint(&a.ui);
    CHECK(strstr(a.visible, "末尾输入法") && !strstr(a.edit.data, "输入法"));
    CHECK(key(&a.ui, YUI_KEY_ESCAPE, 0).handled);
    CHECK(key(&a.ui, YUI_KEY_HOME, 0).handled);
    a.visible[0] = 0;
    yui_paint(&a.ui);
    CHECK(!a.edit.pan && !strncmp(a.visible, chunk, sizeof chunk - 1) && !strstr(a.visible, "末尾"));
    CHECK(click(&a.ui, yui_caret_rect(&a.ui).x + 32, yui_caret_rect(&a.ui).y + 4).handled);
    CHECK(a.edit.caret == 7);
}
static void following(void) {
    Yui ui = {0};
    YuiNode rows[3];
    int offset = 0, limit = 0;
    const int heights[] = {200, 100, 80, 60, 260, 70, 40};
    const int expected[] = {0, 100, 30, 30, 0, 130, 0};
    for (int i = 0; i < 7; i++) {
        if (i == 2) offset = 30;
        if (i == 6) {
            limit = -1;
            offset = 0;
        }
        yui_begin(&ui, rows, 3, (YuiRect){0, 0, 200, 300}, (YuiRenderer){0});
        int root = yui_add(&ui, YUI_ROOT,
                           (YuiSpec){.id = 200,
                                     .kind = YUI_SCROLL_VIEW,
                                     .box = {0, 0, 200, heights[i]},
                                     .scroll = &offset,
                                     .follow_end = &limit});
        CHECK(yui_add(&ui, root, (YuiSpec){.id = 201, .kind = YUI_LABEL, .box = {0, 0, 180, 200}}) >= 0);
        CHECK(yui_end(&ui) && offset == expected[i] && limit == rows[root].overflow);
    }
}
static void flow(void) {
    App a, b;
    init(&a);
    init(&b);
    build(&a);
    build(&b);
    Yui *u = &a.ui;
    const YuiNode *go = yui_find(u, 4);
    CHECK(go && go->rect.w == 156 && go->rect.h == 36);
    CHECK(yui_hit(u, 23, 77) == 4 && yui_hit(u, 5, 2) == 0);
    CHECK(!click(u, 600, 10).handled);
    CHECK(click(u, 34, 82).intent == YUI_INVOKE);
    CHECK(click(u, 250, 82).intent == YUI_HANDLED);
    CHECK(click(u, 35, 128).intent == YUI_CHANGE);
    CHECK(pointer(u, YUI_INPUT_DOWN, 34, 82).handled && yui_captured(u));
    a.rev++;
    build(&a);
    CHECK(pointer(u, YUI_INPUT_UP, 34, 82).intent == YUI_HANDLED && !yui_captured(u));
    CHECK(yui_feed(u, (YuiInput){.type = YUI_INPUT_ACTIVATE, .id = 4, .revision = 1}).intent ==
          YUI_HANDLED);
    CHECK(yui_focus(u, 2) && !b.ui.focus && yui_wants_text(u));
    CHECK(yui_feed(u, (YuiInput){.type = YUI_INPUT_COMPOSE, .text = "yue"}).handled);
    CHECK(key(u, YUI_KEY_ENTER, YUI_COMPOSING).intent == YUI_HANDLED);
    CHECK(yui_feed(u, (YuiInput){.type = YUI_INPUT_TEXT, .text = "越界"}).intent == YUI_CHANGE);
    CHECK(!strcmp(a.text, "越界") && !b.text[0]);
    CHECK(yui_caret_rect(u).x > 33);
    CHECK(key(u, YUI_KEY_ENTER, 0).id == 4);
    CHECK(key(u, YUI_KEY_TAB, 0).handled && u->focus == 4);
    CHECK(key(u, YUI_KEY_TAB, 0).handled && u->focus == 6);
    CHECK(key(u, YUI_KEY_SPACE, 0).value == 1);
    a.secret = true;
    build(&a);
    yui_paint(u);
    CHECK(a.images == 1);
    YuiRect scale = yui_find(u, 8)->rect;
    CHECK(pointer(u, YUI_INPUT_DOWN, scale.x + 2, scale.y + 6).value == 0);
    YuiSignal last = pointer(u, YUI_INPUT_UP, scale.x + scale.w - 1, scale.y + 6);
    CHECK(last.intent == YUI_CHANGE && last.id == 8 && last.value == 100 && !yui_captured(u));
    CHECK(pointer(u, YUI_INPUT_DOWN, scale.x + 2, scale.y + 6).handled);
    CHECK(pointer(u, YUI_INPUT_MOVE, scale.x + scale.w, scale.y + 6).value == 100);
    CHECK(pointer(u, YUI_INPUT_UP, scale.x + scale.w, scale.y + 6).intent == YUI_HANDLED);
    CHECK(yui_focus(u, 8) && key(u, YUI_KEY_RIGHT, 0).value == 50);
    CHECK(yui_focus(u, 7) && key(u, YUI_KEY_ENTER, 0).handled && u->expanded == 7);
    CHECK(key(u, YUI_KEY_DOWN, 0).handled && a.options.state.cursor == 1);
    build(&a);
    yui_paint(u);
    CHECK(a.choices >= 5);
    YuiSignal r = key(u, YUI_KEY_ENTER, 0);
    CHECK(r.intent == YUI_CHANGE && r.value == 1 && !u->expanded);
    CHECK(click(u, 40, 167).handled && u->expanded);
    CHECK(pointer(u, YUI_INPUT_DOWN, 610, 432).handled && !u->expanded);
    build(&a);
    CHECK(pointer(u, YUI_INPUT_UP, 610, 432).handled);
    CHECK(!click(u, 610, 432).handled);
    CHECK(yui_focus(u, 4));
    a.modal = 1;
    build(&a);
    CHECK(u->focus == 42);
    CHECK(!yui_focus(u, 2) && key(u, YUI_KEY_TAB, 0).handled && u->focus == 42);
    a.modal = 2;
    build(&a);
    CHECK(u->focus == 44);
    CHECK(pointer(u, YUI_INPUT_DOWN, 45, 80).handled);
    build(&a);
    r = pointer(u, YUI_INPUT_UP, 45, 80);
    CHECK(r.intent == YUI_CANCEL && r.id == 43);
    CHECK(pointer(u, YUI_INPUT_DOWN, 45, 80).handled);
    CHECK(pointer(u, YUI_INPUT_MOVE, 80, 100).handled);
    CHECK(pointer(u, YUI_INPUT_UP, 45, 80).intent == YUI_HANDLED);
    CHECK(pointer(u, YUI_INPUT_DOWN, 45, 80).handled);
    CHECK(pointer(u, YUI_INPUT_UP, 80, 100).intent == YUI_HANDLED);
    a.modal = 1;
    build(&a);
    CHECK(u->focus == 42);
    CHECK(pointer(u, YUI_INPUT_DOWN, 140, 148).handled &&
          pointer(u, YUI_INPUT_UP, 30, 20).intent == YUI_HANDLED);
    CHECK(key(u, YUI_KEY_ESCAPE, 0).id == 41);
    a.modal = 0;
    build(&a);
    CHECK(u->focus == 4);
    CHECK(yui_focus(u, 40) && a.scroll > 0);
    CHECK(yui_find(u, 40)->clip.h == 28);
    a.scroll = 0;
    build(&a);
    YuiRect list = yui_find(u, 10)->rect;
    CHECK(pointer(u, YUI_INPUT_DOWN, 33, list.y + 4).handled);
    CHECK(pointer(u, YUI_INPUT_MOVE, 33, list.y - 62).handled && a.scroll == 66);
    CHECK(pointer(u, YUI_INPUT_UP, 33, list.y - 62).intent == YUI_HANDLED);
    CHECK(pointer(u, YUI_INPUT_DOWN, 33, list.y + 4).handled);
    last = pointer(u, YUI_INPUT_UP, 33, list.y - 32);
    CHECK(last.intent == YUI_ADJUST && last.id == 10 && a.scroll == 102 && !yui_captured(u));
    CHECK(pointer(u, YUI_INPUT_DOWN, 33, list.y + 4).handled);
    CHECK(u->focus == 14);
    CHECK(a.scroll == 102); /* Focusing the clipped top row must not move it under the pointer. */
    CHECK(yui_feed(u, (YuiInput){.type = YUI_INPUT_WHEEL, .x = 44, .y = list.y + 60, .delta = -18})
              .handled);
    CHECK(pointer(u, YUI_INPUT_UP, 33, list.y - 32).intent == YUI_HANDLED && a.scroll == 84);
    CHECK(yui_focus(u, 12) && a.scroll == 28); /* Keyboard navigation still reveals the row. */
    CHECK(yui_feed(u, (YuiInput){.type = YUI_INPUT_WHEEL, .x = 44, .y = list.y + 60, .delta = INT32_MAX})
              .handled);
    CHECK(a.scroll == yui_find(u, 10)->overflow);
    a.scroll = 0;
    build(&a);
    CHECK(pointer(u, YUI_INPUT_DOWN, 33, 80).handled);
    CHECK(yui_feed(u, (YuiInput){.type = YUI_INPUT_BLUR}).handled && !yui_captured(u) && !u->focus);
}
static void validation(void) {
    Yui ui = {0};
    YuiNode nodes[2];
    YuiRenderer r = {0};
    yui_begin(&ui, nodes, 2, (YuiRect){0, 0, 100, 100}, r);
    CHECK(yui_add(&ui, -1, (YuiSpec){.id = 1, .kind = YUI_ROW}) == 0);
    CHECK(yui_add(&ui, 0, (YuiSpec){.id = 1, .kind = YUI_BUTTON}) == -1);
    CHECK(!yui_end(&ui));
    for (int i = 0; i < YUI_KIND_COUNT; i++) CHECK(yui_kind(yui_kind_name((YuiKind)i)) == (YuiKind)i);
    CHECK(yui_kind(NULL) == YUI_KIND_COUNT);
    CHECK(yui_id(0, "a") != yui_id(1, "a"));
    CHECK(yui_navigate(2, 3, 3, YUI_KEY_DOWN, true) == 0);
    CHECK(yui_navigate(0, 3, 3, YUI_KEY_UP, false) == 0);
    CHECK(yui_navigate(INT_MAX - 2, INT_MAX, INT_MAX, YUI_KEY_PAGE_DOWN, false) == INT_MAX - 1);
    CHECK(!yui_focusable((YuiTarget){YUI_BUTTON, YUI_HIDDEN}));
    CHECK(yui_key_intent((YuiTarget){YUI_FIELD, YUI_SECRET}, YUI_KEY_C, YUI_CONTROL) == YUI_HANDLED);
}
int main(void) {
    validation();
    editing();
    composing();
    editor_lifetime();
    long_editor();
    following();
    flow();
    printf("Yui tree: %u checks\n", checks);
    return 0;
}
