/* Deterministic hostile input sequences. This test needs no platform, renderer
   or file system and runs unchanged on native, Android, Linux and WASI. */
#include "yui/touch.h"
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static unsigned checks, seed = 1234567;
#define CHECK(x)                                                                                         \
    do {                                                                                                 \
        checks++;                                                                                        \
        if (!(x)) {                                                                                      \
            fprintf(stderr, "stress:%d: %s (seed %u)\n", __LINE__, #x, seed);                            \
            exit(2);                                                                                     \
        }                                                                                                \
    } while (0)
static unsigned integer(void) {
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}
static int coord(void) {
    unsigned raw = integer();
    return raw % 64 == 0 ? INT_MIN : raw % 64 == 1 ? INT_MAX : (int)(raw % 480) - 50;
}
static void wrapping(void) {
    YuiLine lines[140];
    YuiParagraph p;
    const char *split = "abc\r\n\n中\r";
    CHECK(yui_wrap(&p, lines, 140, split, strlen(split), 100, 20, YUI_BODY, NULL) == 80);
    CHECK(p.count == 4 && lines[0].length == 3 && !lines[1].length && lines[2].length == 3 &&
          !lines[3].length);
    CHECK(yui_wrap(&p, lines, 140, "", 0, 1, 21, YUI_BODY, NULL) == 21 && !lines[0].length);
    CHECK(yui_wrap(&p, lines, 1, "测试", 6, 3, 20, YUI_BODY, NULL) == 0 && p.count == 0);
    CHECK(!yui_wrap(&p, lines, 140, "\xf8", 1, 10, 20, YUI_BODY, NULL));
    const char *text = "你好，越界 Hello world and some longwordsabccccc 🌊 风向 / gust  翼";
    size_t n = strlen(text);
    for (int width = 1; width <= 400; width++) {
        int h = yui_wrap(&p, lines, 140, text, n, width, 19, YUI_BODY, NULL);
        CHECK(h > 0 && h == p.count * 19);
        size_t at = 0;
        for (int i = 0; i < p.count; i++) {
            YuiLine line = lines[i];
            CHECK(at == line.start && line.length > 0 && at + line.length <= n);
            CHECK(yui_utf8(text + at, line.length));
            unsigned characters = 0;
            int span = 0;
            for (size_t j = at; j < at + line.length; j++) {
                unsigned char c = (unsigned char)text[j];
                if ((c & 0xc0) != 0x80) {
                    characters++;
                    span += c >= 128 ? 16 : 8;
                }
            }
            CHECK(characters == 1 || span <= width);
            at += line.length;
        }
        CHECK(at == n);
    }
}
typedef struct {
    Yui ui;
    YuiNode nodes[40];
    YuiEdit edit;
    char text[64];
    int scroll, last_layer;
    unsigned revision;
    YuiItem items[4];
    YuiOptions choice;
    int map[5];
} State;
static void paint(void *ctx, const YuiDraw *op) {
    State *s = ctx;
    const YuiNode *owner = yui_find(&s->ui, op->owner);
    CHECK(owner && owner->layer >= s->last_layer);
    s->last_layer = owner->layer;
    CHECK(op->clip.w > 0 && op->clip.h > 0 && yui_contains(s->ui.viewport, op->clip.x, op->clip.y) &&
          yui_contains(s->ui.viewport, op->clip.x + op->clip.w - 1, op->clip.y + op->clip.h - 1));
    if (op->shape == YUI_TEXT) {
        CHECK(op->text && yui_utf8(op->text, op->text_bytes ? op->text_bytes : strlen(op->text)));
    }
}
static void mount(State *s, int layers, unsigned buttons, int width, int height) {
    Yui *u = &s->ui;
    yui_begin(u, s->nodes, 40, (YuiRect){0, 0, width, height},
              (YuiRenderer){.host = s, .paint = paint, .capabilities = YUI_RENDER_ALPHA});
    int root = yui_add(u, -1, (YuiSpec){.id = 1, .kind = YUI_PANEL, .gap = 4, .pad = 5});
    for (int j = 0; j < layers; j++) {
        int k = yui_add(u, -1,
                        (YuiSpec){.id = 100u + j * 2u,
                                  .kind = YUI_MODAL,
                                  .pad = 4,
                                  .box = {30, 30, 160, 90},
                                  .flags = YUI_DISMISSIBLE,
                                  .revision = s->revision});
        yui_add(u, k, (YuiSpec){.id = 101u + j * 2u, .kind = YUI_BUTTON, .text = "返回", .grow = 1});
    }
    yui_add(u, root,
            (YuiSpec){.id = 2,
                      .kind = YUI_FIELD,
                      .edit = &s->edit,
                      .box = {.h = 60},
                      .flags = YUI_MULTILINE | YUI_SUBMIT,
                      .revision = s->revision});
    yui_add(u, root,
            (YuiSpec){.id = 3,
                      .kind = YUI_BUTTON,
                      .text = "确认",
                      .flags = buttons | YUI_DEFAULT,
                      .box = {.h = 32},
                      .revision = s->revision});
    yui_add(u, root,
            (YuiSpec){.id = 4,
                      .kind = YUI_CHOICE,
                      .box = {.h = 34},
                      .options = &s->choice,
                      .revision = s->revision});
    int list = yui_add(u, root, (YuiSpec){.id = 5, .kind = YUI_LIST, .scroll = &s->scroll, .grow = 1});
    for (int i = 0; i < 10; i++)
        yui_add(u, list, (YuiSpec){.id = 10u + i, .kind = YUI_ITEM, .text = "预览", .box = {.h = 32}});
    CHECK(yui_end(u));
    s->last_layer = -1;
    yui_paint(u);
}
static YuiSignal pointer(Yui *ui, YuiInputType type, int x, int y) {
    return yui_feed(ui, (YuiInput){.type = type, .x = x, .y = y});
}
static void gestures(void) {
    State s = {0};
    Yui *ui = &s.ui;
    CHECK(yui_edit_init(&s.edit, s.text, sizeof(s.text)));
    s.items[0] = (YuiItem){.id = "foo", .title = "选项一"};
    s.items[1] = (YuiItem){.id = "bar", .title = "选项二"};
    s.choice = (YuiOptions){.items = s.items, .count = 2, .map = s.map, .capacity = 5};
    mount(&s, 0, 0, 320, 315);
    CHECK(yui_focus(ui, 2));
    CHECK(yui_feed(ui, (YuiInput){.type = YUI_INPUT_COMPOSE, .text = "正在输入"}).handled &&
          *ui->composition);
    s.revision++;
    mount(&s, 0, 0, 320, 315);
    CHECK(!*ui->composition && ui->focus == 2);
    mount(&s, 2, 0, 320, 315);
    CHECK(s.last_layer == 2 && yui_hit(ui, 70, 80) == 103 && ui->focus == 103);
    YuiInfo info;
    CHECK(yui_inspect(ui, ui->count - 1, &info) && info.blocked && info.layer == 0);
    pointer(ui, YUI_INPUT_DOWN, 280, 230);
    s.revision++;
    mount(&s, 2, 0, 320, 315);
    CHECK(pointer(ui, YUI_INPUT_UP, 280, 230).intent == YUI_HANDLED);
    mount(&s, 1, 0, 320, 315);
    CHECK(ui->focus == 101 && s.last_layer == 1);
    mount(&s, 0, YUI_INACTIVE, 320, 315);
    CHECK(ui->focus == 2);
    pointer(ui, YUI_INPUT_DOWN, 35, 77);
    mount(&s, 0, 0, 320, 315);
    CHECK(pointer(ui, YUI_INPUT_UP, 35, 77).intent == YUI_HANDLED);
    CHECK(!yui_captured(ui));
    CHECK(pointer(ui, YUI_INPUT_DOWN, 30, 123).handled);
    CHECK(pointer(ui, YUI_INPUT_UP, 30, 123).handled && ui->expanded == 4);
    CHECK(yui_feed(ui, (YuiInput){.type = YUI_INPUT_ACTIVATE, .id = 3}).intent == YUI_HANDLED &&
          ui->expanded == 4);
    s.revision++;
    mount(&s, 0, 0, 320, 315);
    CHECK(!ui->expanded);
    YuiTouch stream = {0};
    CHECK(!yui_touch(ui, &stream, YUI_TOUCH_BEGIN, 7, -4, 0).handled);
    CHECK(!yui_touch(ui, &stream, YUI_TOUCH_ADD, 12, 31, 77).handled);
    CHECK(!yui_touch(ui, &stream, YUI_TOUCH_MOVE, 7, 40, 79).handled);
    CHECK(!yui_touch(ui, &stream, YUI_TOUCH_END, 12, 31, 77).handled && !stream.active);
    CHECK(yui_touch(ui, &stream, YUI_TOUCH_BEGIN, 4, 30, 80).handled && yui_captured(ui));
    CHECK(yui_touch(ui, &stream, YUI_TOUCH_ADD, 5, 14, 170).handled);
    CHECK(yui_touch(ui, &stream, YUI_TOUCH_MOVE, 5, 14, 230).handled);
    CHECK(yui_touch(ui, &stream, YUI_TOUCH_REMOVE, 4, 30, 80).intent == YUI_INVOKE && !yui_captured(ui));
    CHECK(yui_touch(ui, &stream, YUI_TOUCH_END, 5, 14, 130).intent == YUI_HANDLED && !stream.active);
    CHECK(yui_touch(ui, &stream, YUI_TOUCH_BEGIN, 0, 30, 80).handled && yui_captured(ui));
    CHECK(yui_touch(ui, &stream, YUI_TOUCH_MOVE, 0, 45, 84).handled);
    CHECK(yui_touch(ui, &stream, YUI_TOUCH_END, 0, 30, 80).intent == YUI_HANDLED);
    CHECK(yui_touch(ui, &stream, YUI_TOUCH_BEGIN, 0, 30, 80).handled && yui_captured(ui));
    CHECK(yui_touch(ui, &stream, YUI_TOUCH_CANCEL, 0, 0, 0).handled && !yui_captured(ui));
    /* Interleave size, owner and modal transitions with pointer loss,
       keyboard navigation, composition and stale accessibility actions. */
    for (int step = 0; step < 16000; step++) {
        if (step % 7 == 0) {
            if (integer() % 3 == 0) s.revision++;
            mount(&s, integer() % 5 == 0 ? 1 + (int)(integer() % 2) : 0, integer() % 6 ? 0 : YUI_INACTIVE,
                  1 + (int)(integer() % 437), 1 + (int)(integer() % 395));
        }
        YuiInput e = {.type = (YuiInputType)(integer() % (YUI_INPUT_BLUR + 1)),
                      .x = coord(),
                      .y = coord(),
                      .delta = coord(),
                      .key = (YuiKey)(integer() % YUI_KEY_COUNT),
                      .modifiers = integer() % 64,
                      .text = integer() % 5 ? "越界" : "\xc0",
                      .id = 1 + integer() % 20,
                      .pointer = integer() % 2,
                      .revision = integer() % 3 ? 0 : s.revision - 1};
        YuiSignal r = yui_feed(ui, e);
        if (r.intent == YUI_INVOKE || r.intent == YUI_CHANGE) {
            const YuiNode *n = yui_find(ui, r.id);
            CHECK(n && n->layer == ui->depth && !(n->spec.flags & (YUI_HIDDEN | YUI_INACTIVE)));
            if (r.id == 4) CHECK(r.value >= 0 && r.value < s.choice.count);
        }
        CHECK(s.edit.length < sizeof(s.text) && s.edit.caret <= s.edit.length &&
              s.edit.anchor <= s.edit.length);
        CHECK(yui_utf8(s.text, s.edit.length) && !s.text[s.edit.length]);
        CHECK(!ui->expanded || (ui->focus == ui->expanded && s.choice.state.open));
        CHECK(s.scroll >= 0 && s.scroll <= yui_find(ui, 5)->overflow);
        if (step % 59 == 0) {
            yui_feed(ui, (YuiInput){.type = YUI_INPUT_BLUR});
            CHECK(!yui_captured(ui) && !ui->focus && !ui->expanded && !*ui->composition);
        }
    }
}
int main(void) {
    wrapping();
    gestures();
    printf("Yui stress: %u checks\n", checks);
    return 0;
}
