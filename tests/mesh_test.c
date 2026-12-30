#include "yui/mesh.h"
#include "yui/page.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned tests;
#define VERIFY(x)                                                                                        \
    do {                                                                                                 \
        ++tests;                                                                                         \
        if (!(x)) {                                                                                      \
            fprintf(stderr, "line %d: %s\n", __LINE__, #x);                                              \
            exit(1);                                                                                     \
        }                                                                                                \
    } while (0)

typedef struct {
    Yui ui;
    YuiNode nodes[16];
    int root;
    unsigned texts;
    YuiMesh mesh;
    YuiVertex data[4096];
    uint16_t indices[16384];
    YuiBatch batches[64];
} Frame;
static bool add_slot(void *host, const YuiSlot *s) {
    Frame *f = host;
    return yui_add(&f->ui, f->root, s->spec) >= 0;
}
static bool resolve(void *host, const YuiDraw *d, YuiSprite *q) {
    Frame *f = host;
    if (d->shape == YUI_BITMAP) return d->image == 42;
    VERIFY(d->shape == YUI_TEXT && d->text && d->text_bytes > 0);
    f->texts++;
    q->texture = 88;
    q->u0 = 0.2f;
    q->u1 = 0.8f;
    return true;
}
static void alignment(Frame *f) {
    YuiMesh *m = &f->mesh;
    VERIFY(!m->failed && m->vertices && m->indices && m->batches);
    unsigned next = 0;
    for (unsigned i = 0; i < m->batches; i++) {
        YuiBatch *b = &m->buffer.batches[i];
        VERIFY(b->count > 0 && b->count % 3 == 0 && b->first == next);
        VERIFY(yui_contains(m->viewport, b->clip.x, b->clip.y));
        VERIFY(yui_contains(m->viewport, b->clip.x + b->clip.w - 1, b->clip.y + b->clip.h - 1));
        next += b->count;
        for (unsigned j = b->first; j < next; j++) {
            VERIFY(f->indices[j] < m->vertices);
            YuiVertex v = f->data[f->indices[j]];
            if (b->texture == 88) VERIFY(v.u >= 0.2f && v.u <= 0.8f);
        }
    }
    VERIFY(next == m->indices);
}
static const YuiSlot slots[] = {
    {.spec = {.name = "first", .kind = YUI_RULE}},
    {.spec = {.name = "play",
              .kind = YUI_BUTTON,
              .box = {0, 0, 0, 36},
              .text = "开始",
              .style = YUI_BTN_PRIMARY}},
    {.spec = {.name = "line", .kind = YUI_RULE, .box = {0, 0, 0, 1}}},
    {.spec = {.name = "line2", .kind = YUI_RULE, .box = {0, 0, 0, 1}}},
    {.spec = {.name = "label", .kind = YUI_LABEL, .box = {0, 0, 0, 22}, .text = "滑翔"}, .require = 1},
    {.spec =
         {.name = "fx", .kind = YUI_CHECKBOX, .box = {0, 0, 0, 32}, .text = "轨迹", .flags = YUI_MARKED},
     .exclude = 2},
    {.spec = {.name = "ship", .kind = YUI_IMAGE, .box = {0, 0, 0, 80}, .image = 42}},
    {.spec = {.name = "end", .kind = YUI_RULE}}};
static const YuiPage page = {
    .root = {.name = "controls", .id = 40, .kind = YUI_PANEL, .pad = 8, .gap = 6, .revision = 9},
    YUI_SLOTS(slots)};
static void scissors(void) {
    YuiRect vp = {17, -4, 80, 50}, surface = {120, 30, 125, 75};
    YuiRect top = yui_scissor((YuiRect){-9, -8, 32, 9}, vp, surface, false);
    YuiRect low = yui_scissor((YuiRect){17, -4, 6, 5}, vp, surface, true);
    VERIFY(top.x == 120 && top.y == 30 && top.w == 9 && top.h == 8);
    VERIFY(low.x == top.x && low.y == 97 && low.w == top.w && low.h == top.h);
    YuiRect next = yui_scissor((YuiRect){23, 1, 87, 60}, vp, surface, true);
    VERIFY(next.x == low.x + low.w && next.x + next.w == 245);
    VERIFY(next.y == 30 && next.y + next.h == low.y);
    VERIFY(!yui_scissor((YuiRect){97, 4, 30, 30}, vp, surface, true).w);
    VERIFY(!yui_scissor(vp, (YuiRect){0}, surface, false).h);
    VERIFY(!yui_scissor(vp, vp, (YuiRect){INT32_MAX, 0, 1, 2}, true).w);
    VERIFY(!yui_scissor((YuiRect){17, -4, 1, 1}, vp, (YuiRect){0, 0, 2, 2}, false).w);
    YuiRect huge = {INT32_MIN, INT32_MIN, INT32_MAX, INT32_MAX};
    YuiRect whole = yui_scissor(huge, huge, huge, true);
    VERIFY(whole.x == INT32_MIN && whole.w == INT32_MAX && whole.h == INT32_MAX);
}
int main(void) {
    scissors();
    static Frame f;
    YuiRect vp = {7, 8, 240, 184};
    YuiMeshBuffer buffer = {f.data, f.indices, f.batches, 4096, 16384, 64};
    YuiRenderer renderer = yui_mesh_begin(&f.mesh, buffer, vp, &f, resolve, NULL, NULL);
    yui_begin(&f.ui, f.nodes, 16, vp, renderer);
    f.root = yui_add(&f.ui, YUI_ROOT, page.root);
    VERIFY(yui_page_visit(&page, 1, add_slot, &f));
    VERIFY(yui_end(&f.ui) && f.ui.count == 6);
    YuiSlot play = {0};
    VERIFY(yui_page_get(&page, 0, "play", &play));
    VERIFY(play.spec.id == f.nodes[1].spec.id && play.spec.revision == 9);
    VERIFY(!yui_page_get(&page, 0, "label", &play));
    VERIFY(!yui_page_get(&page, 3, "fx", &play));
    VERIFY(!yui_page_get(&page, 3, "end", &play));
    YuiInput e = {.type = YUI_INPUT_ACTIVATE, .id = play.spec.id, .revision = 8};
    VERIFY(!yui_dispatch(&play.spec, e).handled);
    e.revision++;
    VERIFY(yui_dispatch(&play.spec, e).intent == YUI_INVOKE);
    VERIFY(yui_feed(&f.ui, e).intent == YUI_INVOKE);
    yui_paint(&f.ui);
    VERIFY(f.texts == 3);
    alignment(&f);
    VERIFY(f.batches[f.mesh.batches - 1].texture == 42);
    VERIFY(f.batches[f.mesh.batches - 1].clip.h < 80);
    YuiDraw op = {.shape = YUI_BOX, .box = {9, 11, 80, 50}, .color = 0x345678};
    yui_mesh_begin(&f.mesh, buffer, vp, &f, resolve, NULL, NULL);
    yui_mesh_emit(&f.mesh, &op);
    yui_mesh_emit(&f.mesh, &op);
    VERIFY(f.mesh.batches == 1 && f.mesh.vertices == 8 && f.mesh.indices == 12);
    VERIFY(f.data[0].red == 0x34 && f.data[0].green == 0x56 && f.data[0].blue == 0x78 &&
           f.data[0].alpha == 255);
    op.flags = YUI_DRAW_ALPHA;
    op.opacity = 0;
    yui_mesh_emit(&f.mesh, &op);
    VERIFY(f.mesh.vertices == 8);
    op.opacity = 90;
    yui_mesh_emit(&f.mesh, &op);
    VERIFY(f.mesh.vertices == 12 && f.data[8].alpha == 90);
    op.flags = 0;
    op.shape = YUI_CHEVRON_UP;
    yui_mesh_emit(&f.mesh, &op);
    op.shape = YUI_CHEVRON_DOWN;
    yui_mesh_emit(&f.mesh, &op);
    alignment(&f);
    for (unsigned mode = 0; mode < 3; mode++) {
        YuiMeshBuffer small = buffer;
        if (mode == 0) small.vertex_capacity = 3;
        if (mode == 1) small.index_capacity = 2;
        if (mode == 2) small.batch_capacity = 0;
        yui_mesh_begin(&f.mesh, small, vp, &f, resolve, NULL, NULL);
        yui_mesh_emit(&f.mesh, &op);
        VERIFY(f.mesh.failed && !f.mesh.vertices && !f.mesh.indices && !f.mesh.batches);
    }
    VERIFY(yui_key("PageUp") == YUI_KEY_PAGE_UP && yui_key(NULL) == YUI_KEY_NONE);
    for (int i = 0; i <= YUI_SELECT_ALL; i++) VERIFY(*yui_intent_name((YuiIntent)i));
    for (int i = 0; i < YUI_KIND_COUNT; i++) VERIFY(yui_kind(yui_kind_name((YuiKind)i)) == (YuiKind)i);
    printf("%u mesh and page checks passed\n", tests);
    return 0;
}
