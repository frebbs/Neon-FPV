/* =============================================================================
 * game/depth3d/depth3d.c: the depth-buffered 3D pass (see depth3d.h)
 *
 * ENGINE CANDIDATE: no game includes; the engine's renderer, its PostFx HDR
 * format and its shader loader only.
 * ============================================================================= */
#include "game/depth3d/depth3d.h"
#include "game/depth3d/depth3d_shadow.h"   /* the sun's shadow pass */
#include "game/depth3d/depth3d_detail.h"   /* the surface detail pictures */

#include <stddef.h>          /* offsetof */

#include "core/config.h"     /* GAME_WIDTH, GAME_HEIGHT */
#include "render/postfx.h"   /* POSTFX_HDR_FORMAT: the 3D picture is HDR like the scene it goes into */
#include "render/shader.h"

/* The fragment shader's uniform block, member for member (std140: every
 * member a vec4, so a C array of floats matches it with no padding rules). */
typedef struct FragmentUniforms {
    float eye_time[4];
    float fog[4];
    float sun_dir[4];
    float sun_color[4];
    float ambient[4];
    float sky_up[4];
    float planet[4];
    float planet_color[4];
    float sky[4];
    float shadow[4];   /* x: one texel of the shadow map (uv), y: the shadow's strength (0: none) */
    float air[4];      /* x: cloud speed, y: cloud cover, z: the fog's falloff with height, w: sun scatter */
    float detail[4];   /* x: all details' strength, y: their relief (bump) */
    float detail_scale[DEPTH3_MAX_DETAILS / 4][4];   /* repeats per metre of detail 1, 2...; -1: no picture (skip) */
    float light_pos[DEPTH3_MAX_LIGHTS][4];
    float light_color[DEPTH3_MAX_LIGHTS][4];
} FragmentUniforms;

/* The vertex shader's uniform block (depth3d.vert), in the same std140 way. */
typedef struct VertexUniforms {
    float view_projection[16];   /* the camera: world to clip space */
    float sun_matrix[DEPTH3_SHADOW_CASCADES][16];   /* the sun: world to each shadow map (depth3_shadow_matrix) */
    float shadow_bias[4];        /* x, y: metres out along the normal before the near, far shadow test */
} VertexUniforms;

/* ---- Pure helpers ----------------------------------------------------------- */

void depth3_camera_axes(float yaw, float pitch, Vec3 *forward, Vec3 *right, Vec3 *up)
{
    const float sy = SDL_sinf(yaw), cy = SDL_cosf(yaw);
    const float sp = SDL_sinf(pitch), cp = SDL_cosf(pitch);
    /* Yaw 0 looks north (+z); pitch tips the view DOWN (as render3d/view3d.h). */
    const Vec3 f = vec3(sy * cp, -sp, cy * cp);
    const Vec3 r = vec3(cy, 0.0f, -sy);
    if (forward != NULL) *forward = f;
    if (right != NULL) *right = r;
    if (up != NULL) *up = vec3_cross(f, r);   /* forward x right = up, with x east, y up, z north */
}

void depth3_view_projection(const Depth3Scene *scene, float aspect, float out[16])
{
    Vec3 f, r, u;
    depth3_camera_axes(scene->yaw, scene->pitch, &f, &r, &u);
    /* How far across the picture a point at distance 1 ahead is: the
     * horizontal field of view gives x; y is scaled by the picture's shape. */
    const float sx = 1.0f / SDL_tanf(scene->fov_x * 0.5f);
    const float sy = sx * aspect;
    const Vec3 e = scene->eye;
    /* Rows of the matrix: clip x, clip y, clip z, clip w. Stored column by
     * column: element [column * 4 + row]. */
    const float rows[4][4] = {
        { r.x * sx, r.y * sx, r.z * sx, -vec3_dot(r, e) * sx },
        { u.x * sy, u.y * sy, u.z * sy, -vec3_dot(u, e) * sy },
        { 0.0f, 0.0f, 0.0f, scene->near },                     /* reversed depth, no far plane */
        { f.x, f.y, f.z, -vec3_dot(f, e) },                   /* w = the distance ahead */
    };
    for (int col = 0; col < 4; col++) {
        for (int row = 0; row < 4; row++) out[col * 4 + row] = rows[row][col];
    }
}

bool depth3_project(const Depth3Scene *scene, Vec3 p, Vec2 *screen, float *depth)
{
    float m[16];
    depth3_view_projection(scene, (float)GAME_WIDTH / (float)GAME_HEIGHT, m);
    const float in[4] = { p.x, p.y, p.z, 1.0f };
    float clip[4] = { 0 };
    for (int row = 0; row < 4; row++) {
        for (int col = 0; col < 4; col++) clip[row] += m[col * 4 + row] * in[col];
    }
    if (clip[3] < scene->near) return false;
    if (screen != NULL) {
        /* Clip space: -1..1 with +y up; the screen: 0..1920 with y down. */
        screen->x = (clip[0] / clip[3] * 0.5f + 0.5f) * (float)GAME_WIDTH;
        screen->y = (0.5f - clip[1] / clip[3] * 0.5f) * (float)GAME_HEIGHT;
    }
    if (depth != NULL) *depth = clip[2] / clip[3];
    return true;
}

float depth3_material_code(Depth3Pattern pattern, int detail, float strength)
{
    detail = SDL_clamp(detail, 0, DEPTH3_MAX_DETAILS);
    if (detail == 0) return (float)pattern;   /* no detail: the pattern alone, as before details */
    const float step = SDL_clamp(strength, 0.0f, DEPTH3_STRENGTH_MAX) / DEPTH3_STRENGTH_MAX * (float)DEPTH3_STRENGTH_STEPS;
    const int steps = (int)(step + 0.5f);   /* to the nearest step */
    return (float)((int)pattern + DEPTH3_CODE_DETAIL * detail + DEPTH3_CODE_STRENGTH * steps);
}

/* ---- Vertices --------------------------------------------------------------- */

void depth3_begin_collect(Depth3 *d, Depth3Vertex *buffer, Uint32 capacity)
{
    SDL_memset(d, 0, sizeof *d);
    d->collecting = true;
    d->vertices = buffer;
    d->capacity = buffer != NULL ? SDL_min(capacity, (Uint32)DEPTH3_MAX_VERTICES) : 0;
}

void depth3_triangle(Depth3 *d, const Depth3Vertex *a, const Depth3Vertex *b, const Depth3Vertex *c)
{
    if (!d->in_frame || d->vertices == NULL || d->count + 3 > d->capacity) {
        d->dropped += 3;
        return;
    }
    d->vertices[d->count++] = *a;
    d->vertices[d->count++] = *b;
    d->vertices[d->count++] = *c;
}

void depth3_vertices(Depth3 *d, const Depth3Vertex *vertices, Uint32 count)
{
    if (!d->in_frame || d->vertices == NULL || d->count + count > d->capacity) {
        d->dropped += count;
        return;
    }
    SDL_memcpy(&d->vertices[d->count], vertices, count * sizeof *vertices);   /* sizeof *vertices: one vertex's bytes */
    d->count += count;
}

void depth3_polygon(Depth3 *d, const Vec3 *points, int count, Vec3 normal, Color albedo, float emissive,
                    Depth3Pattern pattern)
{
    if (count < 3) return;
    /* One template vertex; only the position changes round the fan. */
    Depth3Vertex v = {
        .nx = normal.x, .ny = normal.y, .nz = normal.z,
        .r = albedo.r, .g = albedo.g, .b = albedo.b,
        .emissive = emissive, .pattern = depth3_material_code(pattern, d->detail, d->detail_strength),
        .see_through = d->see_through,
    };
    Depth3Vertex a = v, b = v, c = v;
    a.x = points[0].x; a.y = points[0].y; a.z = points[0].z;
    for (int i = 1; i + 1 < count; i++) {
        b.x = points[i].x;     b.y = points[i].y;     b.z = points[i].z;
        c.x = points[i + 1].x; c.y = points[i + 1].y; c.z = points[i + 1].z;
        depth3_triangle(d, &a, &b, &c);
    }
}

/* ---- GPU set-up --------------------------------------------------------------- */

/* The first depth format of the list the GPU can render to. */
static SDL_GPUTextureFormat pick_depth_format(SDL_GPUDevice *gpu)
{
    static const SDL_GPUTextureFormat FORMATS[] = {
        SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTUREFORMAT_D24_UNORM, SDL_GPU_TEXTUREFORMAT_D16_UNORM,
    };
    for (size_t i = 0; i < SDL_arraysize(FORMATS); i++) {
        if (SDL_GPUTextureSupportsFormat(gpu, FORMATS[i], SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)) {
            return FORMATS[i];
        }
    }
    return SDL_GPU_TEXTUREFORMAT_INVALID;
}

static SDL_GPUGraphicsPipeline *make_pipeline(Depth3 *d)
{
    SDL_GPUShader *vs = shader_load(d->gpu, "depth3d.vert.spv", SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
    /* 2 samplers: the shadow map, the detail pictures */
    SDL_GPUShader *fs = shader_load(d->gpu, "depth3d.frag.spv", SDL_GPU_SHADERSTAGE_FRAGMENT, 2, 1);
    SDL_GPUGraphicsPipeline *pipeline = NULL;
    if (vs != NULL && fs != NULL) {
        const SDL_GPUVertexBufferDescription buffer = {
            .slot = 0, .pitch = sizeof(Depth3Vertex), .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
        };
        /* Where each input of depth3d.vert sits in a Depth3Vertex (offsetof:
         * the byte offset of a field inside its struct). */
        const SDL_GPUVertexAttribute attributes[4] = {
            { .location = 0, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, .offset = offsetof(Depth3Vertex, x) },
            { .location = 1, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, .offset = offsetof(Depth3Vertex, nx) },
            { .location = 2, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, .offset = offsetof(Depth3Vertex, r) },
            /* emissive, pattern, see_through: three floats side by side */
            { .location = 3, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, .offset = offsetof(Depth3Vertex, emissive) },
        };
        const SDL_GPUColorTargetDescription target = { .format = POSTFX_HDR_FORMAT };   /* opaque: no blending */
        const SDL_GPUGraphicsPipelineCreateInfo info = {
            .vertex_shader = vs,
            .fragment_shader = fs,
            .vertex_input_state = {
                .vertex_buffer_descriptions = &buffer, .num_vertex_buffers = 1,
                .vertex_attributes = attributes, .num_vertex_attributes = 4,
            },
            .primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST,
            /* No culling: the depth test alone decides what shows, so a
             * face's winding never matters. */
            .rasterizer_state = { .fill_mode = SDL_GPU_FILLMODE_FILL, .cull_mode = SDL_GPU_CULLMODE_NONE },
            .multisample_state = { .sample_count = d->samples },
            .depth_stencil_state = {
                .compare_op = SDL_GPU_COMPAREOP_GREATER,   /* reversed depth: nearer is LARGER */
                .enable_depth_test = true,
                .enable_depth_write = true,
            },
            .target_info = {
                .color_target_descriptions = &target, .num_color_targets = 1,
                .depth_stencil_format = d->depth_format, .has_depth_stencil_target = true,
            },
        };
        pipeline = SDL_CreateGPUGraphicsPipeline(d->gpu, &info);
        if (pipeline == NULL) SDL_Log("depth3: SDL_CreateGPUGraphicsPipeline failed: %s", SDL_GetError());
    }
    /* The pipeline keeps what it needs: the shaders can go (NULL is safe). */
    if (vs != NULL) SDL_ReleaseGPUShader(d->gpu, vs);
    if (fs != NULL) SDL_ReleaseGPUShader(d->gpu, fs);
    return pipeline;
}

bool depth3_init(Depth3 *d, SDL_GPUDevice *gpu)
{
    SDL_memset(d, 0, sizeof *d);
    if (gpu == NULL) return false;
    d->gpu = gpu;
    d->depth_format = pick_depth_format(gpu);
    if (d->depth_format == SDL_GPU_TEXTUREFORMAT_INVALID) {
        SDL_Log("depth3: the GPU has no depth format to render to");
        SDL_memset(d, 0, sizeof *d);
        return false;
    }
    /* 4x multisampling (smooth edges) if both targets can have it. */
    d->samples = SDL_GPU_SAMPLECOUNT_1;
    if (SDL_GPUTextureSupportsSampleCount(gpu, POSTFX_HDR_FORMAT, SDL_GPU_SAMPLECOUNT_4) &&
        SDL_GPUTextureSupportsSampleCount(gpu, d->depth_format, SDL_GPU_SAMPLECOUNT_4)) {
        d->samples = SDL_GPU_SAMPLECOUNT_4;
    }
    d->pipeline = make_pipeline(d);
    const Uint32 bytes = (Uint32)(DEPTH3_MAX_VERTICES * sizeof(Depth3Vertex));
    const SDL_GPUBufferCreateInfo vb = { .usage = SDL_GPU_BUFFERUSAGE_VERTEX, .size = bytes };
    const SDL_GPUTransferBufferCreateInfo tb = { .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = bytes };
    d->vertex_buffer = SDL_CreateGPUBuffer(gpu, &vb);
    d->transfer = SDL_CreateGPUTransferBuffer(gpu, &tb);
    const bool detail_ok = depth3_detail_init(d);   /* flat until depth3_load_details */
    if (d->pipeline == NULL || d->vertex_buffer == NULL || d->transfer == NULL || !detail_ok) {
        SDL_Log("depth3: set-up failed: %s", SDL_GetError());
        depth3_shutdown(d);
        return false;
    }
    d->capacity = DEPTH3_MAX_VERTICES;
    return true;
}

static void release_targets(Depth3 *d)
{
    if (d->color != NULL) SDL_ReleaseGPUTexture(d->gpu, d->color);
    if (d->color_msaa != NULL) SDL_ReleaseGPUTexture(d->gpu, d->color_msaa);
    if (d->depth != NULL) SDL_ReleaseGPUTexture(d->gpu, d->depth);
    d->color = d->color_msaa = d->depth = NULL;
    d->width = d->height = 0;
}

void depth3_shutdown(Depth3 *d)
{
    if (d->collecting || d->gpu == NULL) {
        SDL_memset(d, 0, sizeof *d);
        return;
    }
    release_targets(d);
    depth3_shadow_release(d);
    depth3_detail_release(d);
    if (d->pipeline != NULL) SDL_ReleaseGPUGraphicsPipeline(d->gpu, d->pipeline);
    if (d->vertex_buffer != NULL) SDL_ReleaseGPUBuffer(d->gpu, d->vertex_buffer);
    if (d->transfer != NULL) SDL_ReleaseGPUTransferBuffer(d->gpu, d->transfer);
    SDL_memset(d, 0, sizeof *d);
}

static SDL_GPUTexture *make_texture(SDL_GPUDevice *gpu, SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage,
                                    SDL_GPUSampleCount samples, Uint32 w, Uint32 h)
{
    const SDL_GPUTextureCreateInfo info = {
        .type = SDL_GPU_TEXTURETYPE_2D, .format = format, .usage = usage,
        .width = w, .height = h, .layer_count_or_depth = 1, .num_levels = 1, .sample_count = samples,
    };
    return SDL_CreateGPUTexture(gpu, &info);
}

/* The render targets at w x h, made again only when the size changes. */
static bool ensure_targets(Depth3 *d, Uint32 w, Uint32 h)
{
    if (d->color != NULL && d->width == w && d->height == h) return true;
    release_targets(d);
    d->color = make_texture(d->gpu, POSTFX_HDR_FORMAT,
                            SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, SDL_GPU_SAMPLECOUNT_1, w, h);
    if (d->samples != SDL_GPU_SAMPLECOUNT_1) {
        d->color_msaa = make_texture(d->gpu, POSTFX_HDR_FORMAT, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, d->samples, w, h);
    }
    d->depth = make_texture(d->gpu, d->depth_format, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, d->samples, w, h);
    if (d->color == NULL || d->depth == NULL || (d->samples != SDL_GPU_SAMPLECOUNT_1 && d->color_msaa == NULL)) {
        SDL_Log("depth3: render targets %u x %u failed: %s", (unsigned)w, (unsigned)h, SDL_GetError());
        release_targets(d);
        return false;
    }
    d->width = w;
    d->height = h;
    return true;
}

/* ---- The frame --------------------------------------------------------------- */

bool depth3_begin(Depth3 *d, Renderer *r)
{
    d->count = 0;
    d->dropped = 0;
    d->cast_end = UINT32_MAX;   /* everything casts until depth3_end_casters */
    d->see_through = 0.0f;      /* solid until depth3_set_see_through */
    d->detail = 0;              /* no detail until depth3_set_detail */
    d->detail_strength = 0.0f;
    d->in_frame = false;
    if (d->collecting) {
        d->in_frame = d->vertices != NULL;
        return d->in_frame;
    }
    if (d->gpu == NULL || r == NULL || r->collecting || r->cmd == NULL) return false;
    /* The size the renderer drew its scene at last frame: the 3D picture
     * matches it pixel for pixel (sharp at 4K, smaller with RENDER 1080P). */
    const Uint32 w = r->scene_width > 0 ? r->scene_width : (Uint32)GAME_WIDTH;
    const Uint32 h = (Uint32)((float)w * (float)GAME_HEIGHT / (float)GAME_WIDTH + 0.5f);
    if (!ensure_targets(d, w, h)) return false;
    /* cycle = true: if the GPU still reads last frame's vertices, SDL gives
     * fresh memory rather than let us overwrite them. */
    d->vertices = SDL_MapGPUTransferBuffer(d->gpu, d->transfer, true);
    if (d->vertices == NULL) {
        SDL_Log("depth3: SDL_MapGPUTransferBuffer failed: %s", SDL_GetError());
        return false;
    }
    d->capacity = DEPTH3_MAX_VERTICES;
    d->in_frame = true;
    return true;
}

static void set4(float out[4], float a, float b, float c, float e)
{
    out[0] = a; out[1] = b; out[2] = c; out[3] = e;
}

static void fill_uniforms(const Depth3 *d, const Depth3Scene *s, FragmentUniforms *u)
{
    SDL_memset(u, 0, sizeof *u);
    const Vec3 sun = vec3_normalise(s->sun_dir, vec3(0.0f, 1.0f, 0.0f));
    const Vec3 planet = vec3_normalise(s->planet_dir, vec3(0.0f, 0.0f, 1.0f));
    const int lights = SDL_clamp(s->light_count, 0, DEPTH3_MAX_LIGHTS);
    set4(u->eye_time, s->eye.x, s->eye.y, s->eye.z, s->time);
    set4(u->fog, s->fog.r, s->fog.g, s->fog.b, s->fog_density);
    set4(u->sun_dir, sun.x, sun.y, sun.z, 0.0f);
    set4(u->sun_color, s->sun.r, s->sun.g, s->sun.b, 0.0f);
    set4(u->ambient, s->ambient.r, s->ambient.g, s->ambient.b, (float)lights);
    set4(u->sky_up, s->sky_up.r, s->sky_up.g, s->sky_up.b, 0.0f);
    set4(u->planet, planet.x, planet.y, planet.z, s->planet_radius);
    set4(u->planet_color, s->planet_color.r, s->planet_color.g, s->planet_color.b, 0.0f);
    set4(u->sky, s->sky_zenith.r, s->sky_zenith.g, s->sky_zenith.b, (float)s->sky);
    const bool shadows = s->shadow_map_size > 0;
    set4(u->shadow, shadows ? 1.0f / (float)s->shadow_map_size : 0.0f,
         shadows ? SDL_clamp(s->shadow_strength, 0.0f, 1.0f) : 0.0f, 0.0f, 0.0f);
    set4(u->air, s->cloud_speed, SDL_clamp(s->cloud_cover, 0.0f, 1.0f), SDL_max(s->fog_falloff, 0.0f),
         SDL_max(s->sun_scatter, 0.0f));
    set4(u->detail, SDL_max(s->detail_strength, 0.0f), SDL_max(s->detail_bump, 0.0f), 0.0f, 0.0f);
    for (int i = 0; i < DEPTH3_MAX_DETAILS; i++) {
        const bool on = i < d->detail_count && (d->detail_loaded & (1u << i)) != 0;
        const float tile = s->detail_tile[i] > 0.0f ? s->detail_tile[i] : 2.0f;
        u->detail_scale[i / 4][i % 4] = on ? 1.0f / tile : -1.0f;
    }
    for (int i = 0; i < lights; i++) {
        const Depth3Light *l = &s->lights[i];
        set4(u->light_pos[i], l->pos.x, l->pos.y, l->pos.z, SDL_max(l->radius, 0.001f));
        set4(u->light_color[i], l->color.r, l->color.g, l->color.b, 0.0f);
    }
}

void depth3_set_see_through(Depth3 *d, float see_through)
{
    d->see_through = SDL_clamp(see_through, 0.0f, 1.0f);
}

void depth3_set_detail(Depth3 *d, int detail, float strength)
{
    d->detail = SDL_clamp(detail, 0, DEPTH3_MAX_DETAILS);
    d->detail_strength = SDL_clamp(strength, 0.0f, DEPTH3_STRENGTH_MAX);
}

void depth3_end_casters(Depth3 *d)
{
    if (d->in_frame) d->cast_end = d->count;
}

void depth3_end(Depth3 *d, Renderer *r, const Depth3Scene *scene)
{
    if (!d->in_frame) return;
    d->in_frame = false;
    if (d->collecting) return;
    SDL_UnmapGPUTransferBuffer(d->gpu, d->transfer);
    d->vertices = NULL;   /* no longer valid: unmapped */

    if (d->count > 0) {
        SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(r->cmd);
        const SDL_GPUTransferBufferLocation src = { .transfer_buffer = d->transfer, .offset = 0 };
        const SDL_GPUBufferRegion dst = { .buffer = d->vertex_buffer, .offset = 0, .size = d->count * (Uint32)sizeof(Depth3Vertex) };
        SDL_UploadToGPUBuffer(copy, &src, &dst, true);
        SDL_EndGPUCopyPass(copy);
    }

    /* The sun's view first: the main pass reads it. */
    VertexUniforms vu;
    SDL_memset(&vu, 0, sizeof vu);
    for (int c = 0; c < DEPTH3_SHADOW_CASCADES; c++) depth3_shadow_matrix(scene, c, vu.sun_matrix[c]);
    /* The far map's texels are wider: its push out along the normal grows with them. */
    vu.shadow_bias[0] = scene->shadow_normal_bias;
    vu.shadow_bias[1] = scene->shadow_normal_bias * SDL_max(scene->shadow_far_range / SDL_max(scene->shadow_range, 1.0f), 1.0f);
    const bool shadow_ok = depth3_shadow_pass(d, r, scene, &vu.sun_matrix[0][0]);

    const bool msaa = d->color_msaa != NULL;
    SDL_GPUColorTargetInfo color = {
        .texture = msaa ? d->color_msaa : d->color,
        .clear_color = { scene->fog.r, scene->fog.g, scene->fog.b, 1.0f },
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = msaa ? SDL_GPU_STOREOP_RESOLVE : SDL_GPU_STOREOP_STORE,
        .resolve_texture = msaa ? d->color : NULL,
        .cycle = true,
    };
    const SDL_GPUDepthStencilTargetInfo depth = {
        .texture = d->depth,
        .clear_depth = 0.0f,   /* reversed depth: 0 is "infinitely far" */
        .load_op = SDL_GPU_LOADOP_CLEAR,
        .store_op = SDL_GPU_STOREOP_DONT_CARE,
        .stencil_load_op = SDL_GPU_LOADOP_DONT_CARE,
        .stencil_store_op = SDL_GPU_STOREOP_DONT_CARE,
        .cycle = true,
    };
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(r->cmd, &color, 1, &depth);
    if (pass == NULL) {
        SDL_Log("depth3: SDL_BeginGPURenderPass failed: %s", SDL_GetError());
        return;
    }
    if (d->count > 0 && shadow_ok) {
        depth3_view_projection(scene, (float)d->width / (float)d->height, vu.view_projection);
        FragmentUniforms uniforms;
        fill_uniforms(d, scene, &uniforms);
        SDL_BindGPUGraphicsPipeline(pass, d->pipeline);
        const SDL_GPUBufferBinding binding = { .buffer = d->vertex_buffer, .offset = 0 };
        SDL_BindGPUVertexBuffers(pass, 0, &binding, 1);
        const SDL_GPUTextureSamplerBinding samplers[2] = {
            { .texture = d->shadow_map, .sampler = d->shadow_sampler },
            { .texture = d->detail_map, .sampler = d->detail_sampler },
        };
        SDL_BindGPUFragmentSamplers(pass, 0, samplers, 2);
        SDL_PushGPUVertexUniformData(r->cmd, 0, &vu, sizeof vu);
        SDL_PushGPUFragmentUniformData(r->cmd, 0, &uniforms, sizeof uniforms);
        SDL_DrawGPUPrimitives(pass, d->count, 1, 0, 0);
    }
    SDL_EndGPURenderPass(pass);

    /* The picture into the 2D batch, over the whole game area. A Texture
     * here only BORROWS d->color: nothing is loaded or released. */
    const Texture picture = { .gpu_texture = d->color, .width = (int)d->width, .height = (int)d->height };
    renderer_sprite(r, &picture, vec2((float)GAME_WIDTH * 0.5f, (float)GAME_HEIGHT * 0.5f),
                    (float)GAME_WIDTH, (float)GAME_HEIGHT, 0.0f, (Color){ 1.0f, 1.0f, 1.0f, 1.0f });
}
