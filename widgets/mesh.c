#include "yui/mesh.h"
#include <float.h>

static int edge(int64_t point, int logical, int pixels) {
    return (int)((point * pixels + logical / 2) / logical);
}
YuiRect yui_scissor(YuiRect clip, YuiRect viewport, YuiRect target, bool bottom_left) {
    if (viewport.w <= 0 || viewport.h <= 0 || target.w <= 0 || target.h <= 0 ||
        target.x > INT32_MAX - target.w || target.y > INT32_MAX - target.h)
        return (YuiRect){0};
    clip = yui_clip(clip, viewport);
    if (!clip.w || !clip.h) return (YuiRect){0};
    int64_t x = (int64_t)clip.x - viewport.x, y = (int64_t)clip.y - viewport.y;
    int left = edge(x, viewport.w, target.w), right = edge(x + clip.w, viewport.w, target.w);
    int top = edge(y, viewport.h, target.h), bottom = edge(y + clip.h, viewport.h, target.h);
    if (left == right || top == bottom) return (YuiRect){0};
    return (YuiRect){target.x + left, target.y + (bottom_left ? target.h - bottom : top), right - left,
                     bottom - top};
}
static int width_of(void *ctx, const char *s, size_t n, YuiFont font) {
    YuiMesh *m = ctx;
    return m->measure(m->host, s, n, font);
}
YuiRenderer yui_mesh_begin(YuiMesh *m, YuiMeshBuffer b, YuiRect viewport, void *host, YuiResolve resolve,
                           YuiMeasure measure, const YuiTheme *theme) {
    if (!m) return (YuiRenderer){0};
    *m = (YuiMesh){
        .buffer = b, .viewport = viewport, .host = host, .resolve = resolve, .measure = measure};
    m->failed = !b.vertices || !b.indices || !b.batches || viewport.w <= 0 || viewport.h <= 0;
    return (YuiRenderer){m, yui_mesh_emit, measure ? width_of : NULL, theme, YUI_RENDER_ALPHA};
}
static bool same(YuiRect a, YuiRect b) {
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}
static bool reserve(YuiMesh *m, YuiRect clip, uintptr_t texture, unsigned vertices, unsigned indices) {
    if (m->failed) return false;
    YuiMeshBuffer *b = &m->buffer;
    if (vertices > b->vertex_capacity - m->vertices || vertices > 65536u - m->vertices ||
        indices > b->index_capacity - m->indices) {
        m->failed = true;
        return false;
    }
    YuiBatch *last = m->batches ? &b->batches[m->batches - 1] : NULL;
    if (!last || last->texture != texture || !same(last->clip, clip)) {
        if (m->batches >= b->batch_capacity) {
            m->failed = true;
            return false;
        }
        last = &b->batches[m->batches++];
        *last = (YuiBatch){texture, clip, m->indices, 0};
    }
    last->count += indices;
    return true;
}
static uint16_t vertex(YuiMesh *m, float x, float y, float u, float v, uint32_t c, uint8_t a) {
    uint32_t i = m->vertices++;
    m->buffer.vertices[i] = (YuiVertex){x, y, u, v, (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c, a};
    return (uint16_t)i;
}
static void triangle(YuiMesh *m, unsigned a, unsigned b, unsigned c) {
    uint16_t *out = m->buffer.indices + m->indices;
    out[0] = (uint16_t)a;
    out[1] = (uint16_t)b;
    out[2] = (uint16_t)c;
    m->indices += 3;
}
static void quad(YuiMesh *m, YuiRect clip, YuiSprite q, uint32_t color) {
    if (q.x1 <= q.x0 || q.y1 <= q.y0) return;
    if (!reserve(m, clip, q.texture, 4, 6)) return;
    unsigned base = m->vertices;
    vertex(m, q.x0, q.y0, q.u0, q.v0, color, 255);
    vertex(m, q.x1, q.y0, q.u1, q.v0, color, 255);
    vertex(m, q.x1, q.y1, q.u1, q.v1, color, 255);
    vertex(m, q.x0, q.y1, q.u0, q.v1, color, 255);
    triangle(m, base, base + 1, base + 2);
    triangle(m, base, base + 2, base + 3);
}
static float smaller(float a, float b) {
    return a < b ? a : b;
}
static void rectangle(YuiMesh *m, YuiRect clip, YuiSprite q, float radius, uint32_t color) {
    float r = smaller(radius, smaller(q.x1 - q.x0, q.y1 - q.y0) * 0.5f);
    if (r <= 0.5f) {
        quad(m, clip, q, color);
        return;
    }
    /* Six segments per rounded corner. A one-unit inner fringe gives
       subpixel coverage without multisampling or a shader dependency. */
    static const float unit[7] = {0, 0.25881905f, 0.5f, 0.70710678f, 0.8660254f, 0.96592583f, 1};
    enum { N = 28 };
    if (!reserve(m, clip, 0, 2 * N + 1, 9 * N)) return;
    unsigned mid = vertex(m, (q.x0 + q.x1) * 0.5f, (q.y0 + q.y1) * 0.5f, 0, 0, color, 255);
    for (int corner = 0; corner < 4; corner++) {
        float x = corner == 0 || corner == 3 ? q.x0 + r : q.x1 - r;
        float y = corner < 2 ? q.y0 + r : q.y1 - r;
        for (int j = 0; j <= 6; j++) {
            float dx = corner % 2 ? unit[j] : unit[6 - j], dy = corner % 2 ? unit[6 - j] : unit[j];
            if (corner == 0 || corner == 3) dx = -dx;
            if (corner < 2) dy = -dy;
            float core = r - smaller(r, 0.85f);
            vertex(m, x + core * dx, y + core * dy, 0, 0, color, 255);
            vertex(m, x + r * dx, y + r * dy, 0, 0, color, 0);
        }
    }
    for (unsigned k = 0; k < N; k++) {
        unsigned a = mid + 1 + k * 2, b = mid + 1 + ((k + 1) % N) * 2;
        triangle(m, mid, a, b);
        triangle(m, a, a + 1, b + 1);
        triangle(m, a, b + 1, b);
    }
}
static void segment(YuiMesh *m, YuiRect clip, float x0, float y0, float x1, float y1, uint32_t color) {
    float dx = x1 - x0, dy = y1 - y0;
    float a = dx < 0 ? -dx : dx, b = dy < 0 ? -dy : dy;
    float length = (a > b ? a : b) + 0.414f * smaller(a, b);
    if (length < 0.001f || !reserve(m, clip, 0, 8, 18)) return;
    float x = -dy / length, y = dx / length;
    unsigned base = m->vertices;
    for (int j = 0; j < 4; j++) {
        float gap = j == 0 ? -1.6f : j == 1 ? -0.6f : j == 2 ? 0.6f : 1.6f;
        uint8_t alpha = j == 0 || j == 3 ? 0 : 255;
        vertex(m, x0 + gap * x, y0 + gap * y, 0, 0, color, alpha);
        vertex(m, x1 + gap * x, y1 + gap * y, 0, 0, color, alpha);
        if (j) {
            unsigned a0 = base + 2u * (unsigned)(j - 1);
            triangle(m, a0, a0 + 1, a0 + 2);
            triangle(m, a0 + 2, a0 + 1, a0 + 3);
        }
    }
}
static bool finite_value(float x) {
    return x >= -FLT_MAX && x <= FLT_MAX;
}
static void append(YuiMesh *m, const YuiDraw *op) {
    if (!m || m->failed || !op || op->box.w <= 0 || op->box.h <= 0) return;
    YuiRect clip = op->clip.w > 0 && op->clip.h > 0 ? yui_clip(m->viewport, op->clip) : m->viewport;
    YuiRect r = op->box, visible = yui_clip(clip, r);
    if (!visible.w || !visible.h) return;
    float x = (float)r.x, y = (float)r.y, w = (float)r.w, h = (float)r.h;
    YuiSprite q = {0, x, y, x + w, y + h, 0, 0, 1, 1};
    if (op->shape == YUI_TEXT || op->shape == YUI_BITMAP) {
        q.texture = op->image;
        if ((m->resolve && !m->resolve(m->host, op, &q)) || !finite_value(q.x0) || !finite_value(q.y0) ||
            !finite_value(q.x1) || !finite_value(q.y1) || !finite_value(q.u0) || !finite_value(q.v0) ||
            !finite_value(q.u1) || !finite_value(q.v1)) {
            m->failed = true;
            return;
        }
        if (q.x1 <= q.x0 || q.y1 <= q.y0) return;
        if (!q.texture) {
            m->failed = true;
            return;
        }
        quad(m, visible, q, op->shape == YUI_TEXT ? op->color : 0xffffff);
        return;
    }
    if (same(visible, r)) clip = m->viewport;
    if (op->shape == YUI_BOX) {
        float radius = (float)op->radius;
        if (op->stroke > 0) {
            float d = (float)op->stroke;
            rectangle(m, clip, q, radius, op->border);
            q.x0 += d;
            q.y0 += d;
            q.x1 -= d;
            q.y1 -= d;
            radius -= d;
        }
        rectangle(m, clip, q, radius, op->color);
    } else if (op->shape == YUI_CHECK) {
        segment(m, clip, x + .22f * w, y + .5f * h, x + .44f * w, y + .72f * h, op->color);
        segment(m, clip, x + .4f * w, y + .72f * h, x + .80f * w, y + .28f * h, op->color);
    } else if (op->shape == YUI_CHEVRON_UP || op->shape == YUI_CHEVRON_DOWN) {
        bool down = op->shape == YUI_CHEVRON_DOWN;
        float a = y + (down ? .36f : .64f) * h, b = y + (down ? .64f : .36f) * h;
        segment(m, clip, x + .2f * w, a, x + .53f * w, b, op->color);
        segment(m, clip, x + .47f * w, b, x + .8f * w, a, op->color);
    } else
        m->failed = true;
}

void yui_mesh_emit(void *ctx, const YuiDraw *op) {
    YuiMesh *m = ctx;
    if (!m || !op || m->failed) return;
    bool translucent = (op->flags & YUI_DRAW_ALPHA) != 0;
    if (translucent && !op->opacity) return;
    unsigned first = m->vertices;
    append(m, op);
    if (translucent && op->opacity != 255) {
        for (unsigned i = first; i < m->vertices; i++) {
            YuiVertex *v = &m->buffer.vertices[i];
            v->alpha = (uint8_t)((v->alpha * op->opacity + 127) / 255);
        }
    }
}
