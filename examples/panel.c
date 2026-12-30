/* Minimal host. Replace draw() with your own renderer and feed real input. */
#include <yui/ui.h>
#include <stdio.h>

typedef struct {
    Yui ui;
    YuiNode nodes[2];
    bool grid;
    unsigned checks;
} Panel;

static void draw(void *host, const YuiDraw *op) {
    Panel *p = host;
    if (op->shape == YUI_CHECK) p->checks++;
    if (op->shape == YUI_TEXT) printf("%.*s\n", (int)op->text_bytes, op->text);
}

static bool frame(Panel *p) {
    YuiRenderer renderer = {.host = p, .paint = draw};
    yui_begin(&p->ui, p->nodes, 2, (YuiRect){0, 0, 240, 72}, renderer);
    int root = yui_add(&p->ui, YUI_ROOT, (YuiSpec){.id = 1, .kind = YUI_PANEL, .pad = 12});
    yui_add(&p->ui, root,
            (YuiSpec){.id = 2,
                      .kind = YUI_CHECKBOX,
                      .text = "Show grid",
                      .flags = p->grid ? YUI_MARKED : 0,
                      .grow = 1});
    if (!yui_end(&p->ui)) return false;
    yui_paint(&p->ui);
    return true;
}

int main(void) {
    Panel panel = {0};
    if (!frame(&panel) || panel.checks) return 1;
    YuiInput event = {.type = YUI_INPUT_DOWN, .x = 24, .y = 36};
    if (!yui_feed(&panel.ui, event).handled) return 2;
    event.type = YUI_INPUT_UP;
    YuiSignal s = yui_feed(&panel.ui, event);
    if (s.intent == YUI_CHANGE && s.id == 2) panel.grid = s.value != 0;
    if (!frame(&panel) || panel.checks != 1) return 3;
    puts("Grid enabled");
    return 0;
}
