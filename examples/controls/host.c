/* A client of the public C API. All window, font, frame and device ownership
   stays with the caller. There is one independent panel per Wasm instance. */
#include "yui/pointer.h"
#include <stddef.h>

#define API(name) __attribute__((export_name(name)))
#define LENGTH(a) ((int)(sizeof(a) / sizeof(a[0])))
#define BASIC(key, title) {key, title, NULL, NULL, NULL}
__attribute__((import_module("host"), import_name("paint"))) extern void
host_paint(int shape, int x, int y, int w, int h, uint32_t fill, uint32_t stroke, int radius, int weight,
           const char *text, int font, int align);

static const YuiItem modes[] = {{"ridge-2", "远山 · 通用", "ridge-2", NULL, "推荐"},
                                {"pine-mini", "青松 · 轻量", "pine-mini", NULL, NULL},
                                {"ink-code", "墨石 · 代码", "ink-code", NULL, NULL},
                                {"dawn-vl", "晨曦 · 视觉", "dawn-vl", NULL, NULL},
                                {"island-pro", "屿 · 推理", "island-pro", NULL, NULL},
                                {"river-long", "长河 · 长文本", "river-long", NULL, NULL},
                                {"wind-flash", "微风 · 快速", "wind-flash", NULL, NULL}};
static const YuiItem levels[] = {BASIC("", "跟随默认"),     BASIC("low", "low"),
                                 BASIC("medium", "medium"), BASIC("high", "high"),
                                 BASIC("xhigh", "xhigh"),   BASIC("max", "max"),
                                 BASIC("ultra", "ultra"),   BASIC("persistent", "persistent")};
static const YuiItem speeds[] = {BASIC("", "跟随默认"),
                                 BASIC("standard", "standard"),
                                 {"expedited", "Fast", "expedited", "Fast", NULL},
                                 BASIC("flex", "flex")};
static const YuiItem winds[] = {BASIC("breeze", "微风"), BASIC("gust", "疾风"), BASIC("gale", "烈风")};
typedef struct {
    const YuiItem *items;
    int count, selected;
} Source;
static Source sources[] = {{modes, LENGTH(modes), 0},
                           {levels, LENGTH(levels), 2},
                           {speeds, LENGTH(speeds), 0},
                           {winds, LENGTH(winds), 0}};
enum { SCENE = 3, BUFFER = 256 };
static char query[BUFFER], saved[LENGTH(sources)][BUFFER];
static int kind, map[9];
static YuiChoice state;
static YuiGesture gesture;
static YuiPopup popup;
static YuiPlacement layout;
static YuiPalette alternate = {0xffffff, 0xe4dfea, 0x2e2935, 0x696474, 0x684e9e,
                               0xf0ebfa, 0xf4f2f9, 0xe6dcf8, 10,       8};
static YuiPalette night = {0x163635, 0x3c5b58, 0xf3faf8, 0xc0dad4, 0x9de7cc,
                           0x29534b, 0x244940, 0x356659, 10,       8};

static void emit(void *unused, const YuiDraw *d) {
    (void)unused;
    host_paint(d->shape, d->box.x, d->box.y, d->box.w, d->box.h, d->color, d->border, d->radius,
               d->stroke, d->text, d->font, d->align);
}

static YuiItem item(int i) {
    if (i == YUI_CUSTOM) return (YuiItem){saved[kind], saved[kind], NULL, NULL, "自定义"};
    return sources[kind].items[i];
}
static YuiItem row(void *unused, int i) {
    (void)unused;
    if (map[i] == YUI_CUSTOM && *query) return (YuiItem){query, query, NULL, NULL, "自定义"};
    return item(map[i]);
}

static void place(void) {
    popup = yui_popup_place(layout, state.count);
    yui_choice_page(&state, popup.page);
    if (popup.page) layout.side = popup.above ? -1 : 1;
}
static void filter(bool editing) {
    Source *src = &sources[kind];
    YuiFilter f = {item(src->selected).id, query, kind != SCENE, editing, true};
    yui_choice_filter(&state, src->items, src->count, f, map, LENGTH(map));
    place();
}

API("layout") void arrange(int index, int width, int height) {
    if (index < 0 || index >= LENGTH(sources) || width < 180 || width > 8192 || height < 160 ||
        height > 8192)
        return;
    if (index != kind) {
        yui_choice_event(&state, (YuiEvent){.action = YUI_DISMISS});
        kind = index;
    }
    yui_choice_pointer(&state, &gesture, layout.field, popup, (YuiPointer){.type = YUI_LOST});
    bool game = kind == SCENE;
    int w = game ? 142 : width < 520 ? width - 40 : 420;
    int x = game ? width - w - 16 : (width - w) / 2;
    layout = (YuiPlacement){.viewport = {10, 8, width - 20, height - 16},
                            .field = {x, game ? 16 : 56, w, game ? 40 : 44},
                            .caption = game ? 0 : 28,
                            .gap = 6,
                            .inset = 6,
                            .row_height = kind == 0 ? 54 : 42,
                            .limit = game ? 3 : 6,
                            .align_end = game};
    place();
}

API("draw") void draw(int theme, int focused) {
    YuiPainter painter = {emit, NULL, theme == 1 ? &alternate : theme == 2 ? &night : NULL};
    YuiItem selected = item(sources[kind].selected);
    const char *shown = kind == 0 ? selected.id : selected.title;
    if (state.open && kind != SCENE && *query) shown = query;
    yui_draw_choice_field(painter, layout.field, shown, "跟随默认", focused != 0, state.open);
    yui_draw_choice_list(painter, &state, popup, row, NULL, "没有匹配项");
}

static int handle(YuiResult r) {
    if (r == YUI_REQUEST_OPEN) {
        layout.side = 0;
        query[0] = 0;
        filter(false);
    } else if (r == YUI_COMMIT) {
        int selected = map[state.cursor];
        if (selected == YUI_CUSTOM && *query) {
            for (int i = 0; i < BUFFER; ++i) {
                saved[kind][i] = query[i];
                if (!query[i]) break;
            }
        }
        sources[kind].selected = selected;
    }
    return r;
}

API("pointer") int pointer(int type, int x, int y, int lines) {
    if (type < YUI_MOVE || type > YUI_LOST) return YUI_PASS;
    return handle(yui_choice_pointer(&state, &gesture, layout.field, popup,
                                     (YuiPointer){(YuiPointerType)type, x, y, lines}));
}
API("key") int key(int action) {
    if (action < YUI_UP || action > YUI_TOGGLE) return YUI_PASS;
    return handle(yui_choice_event(&state, (YuiEvent){.action = (YuiAction)action}));
}
API("buffer") char *buffer(void) {
    return query;
}
API("edit") void edit(void) {
    if (!state.open || kind == SCENE) return;
    query[BUFFER - 1] = 0;
    filter(true);
}
API("value") const char *value(void) {
    return item(sources[kind].selected).id;
}
API("title") const char *title(int index) {
    if (index < 0) return item(sources[kind].selected).title;
    if (!state.open || index >= state.count) return NULL;
    return row(NULL, index).title;
}
API("inspect") int inspect(int field) {
    switch (field) {
    case 0:
        return state.open;
    case 1:
        return state.cursor;
    case 2:
        return state.pressed;
    case 3:
        return state.first;
    case 4:
        return state.count;
    case 5:
        return popup.page;
    case 6:
        return sources[kind].selected;
    case 7:
        return layout.field.x;
    case 8:
        return layout.field.y;
    case 9:
        return layout.field.w;
    case 10:
        return layout.field.h;
    case 11:
        return popup.list.x;
    case 12:
        return popup.list.y;
    case 13:
        return popup.row_height;
    case 14:
        return state.checked;
    case 15:
        return (int)state.revision;
    default:
        return -1;
    }
}
