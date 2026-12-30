#ifndef YUI_MESH_H
#define YUI_MESH_H
#include "ui.h"
#ifdef __cplusplus
extern "C" {
#endif

/* Optional indexed triangle output. Coordinates and scissors are in logical
   UI units, origin top left. RGBA bytes are straight alpha. A texture handle
   of zero means untextured color. Disable backface culling for the UI pass. */
typedef struct {
    float x, y, u, v;
    uint8_t red, green, blue, alpha;
} YuiVertex;
typedef struct {
    uintptr_t texture;
    YuiRect clip;
    uint32_t first, count;
} YuiBatch;
typedef struct {
    uintptr_t texture;
    float x0, y0, x1, y1, u0, v0, u1, v1;
} YuiSprite;
/** Resolve a run or image to a host-owned texture region.
 * @param host Context provided to yui_mesh_begin.
 * @param op Temporary text or bitmap command.
 * @param out Initially the full layout box. Set texture and UVs, or an empty quad to skip.
 *     Keep textures alive until all batches have been consumed.
 * @return True on success or intentional skip. False fails this frame.
 */
typedef bool (*YuiResolve)(void *host, const YuiDraw *op, YuiSprite *out);
typedef struct {
    YuiVertex *vertices;
    uint16_t *indices;
    YuiBatch *batches;
    uint32_t vertex_capacity, index_capacity, batch_capacity;
} YuiMeshBuffer;
typedef struct {
    YuiMeshBuffer buffer;
    uint32_t vertices, indices, batches;
    YuiRect viewport;
    void *host;
    YuiResolve resolve;
    YuiMeasure measure;
    bool failed;
} YuiMesh;

/** Reset the mesh and bind storage for one frame. Discard any failed frame.
 * @param mesh Persistent mesh state for this frame.
 * @param buffer Borrowed vertex, 16-bit index and batch buffers, with element capacities.
 * @param viewport Logical clip for the frame.
 * @param host Opaque user context for callbacks.
 * @param resolve Texture resolver for text and images. Required for text.
 * @param measure Optional text measurement callback.
 * @param theme Optional borrowed theme.
 * @return Renderer for yui_begin, or zero for a NULL mesh. Check mesh.failed before submission.
 */
YuiRenderer yui_mesh_begin(YuiMesh *mesh, YuiMeshBuffer buffer, YuiRect viewport, void *host,
                           YuiResolve resolve, YuiMeasure measure, const YuiTheme *theme);

/** Append one command to the active mesh. Do not submit a partially failed mesh.
 * @param mesh YuiMesh pointer initialized by yui_mesh_begin.
 * @param op Synchronous draw command. Missing textures, failed resolution or exhausted storage set
 *     mesh.failed.
 */
void yui_mesh_emit(void *mesh, const YuiDraw *op);

/** Map a clipped region to pixel coordinates, rounding shared edges consistently.
 * @param clip Logical top-left clip.
 * @param viewport Logical top-left viewport.
 * @param target Framebuffer destination in pixels using the framebuffer origin.
 * @param bottom_left True for a lower-left framebuffer origin, as in OpenGL.
 * @return Pixel scissor, or an empty rectangle for empty or unrepresentable input.
 */
YuiRect yui_scissor(YuiRect clip, YuiRect viewport, YuiRect target, bool bottom_left);
#ifdef __cplusplus
}
#endif
#endif
