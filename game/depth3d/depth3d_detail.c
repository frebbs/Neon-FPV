/* =============================================================================
 * game/depth3d/depth3d_detail.c: surface detail pictures (see depth3d.h)
 *
 * THE IDEA. A flat colour with a pattern looks clean but new; real surfaces
 * have fine wear: grime, scratches, grain, pores. Those come from a few
 * GREYSCALE pictures (assets/textures/), each made to repeat with no seam.
 * The shader (depth3d.frag) reads one where a face asks for it and shades
 * the colour a little lighter or darker round 1.0, and tilts the normal a
 * little by the picture's slope (a faint relief the light picks out). The
 * pictures are only DETAIL over the material: they never replace its colour.
 *
 * WHAT LOADING DOES to each picture, once, so the shader's work is a single
 * read per projection:
 *   1. Read it (texture_decode: RGBA bytes) and take its grey (luminance).
 *   2. Scale it to DEPTH3_DETAIL_SIZE square, wrapping round its edges, so it
 *      still repeats with no seam (every layer of an array texture has one size).
 *   3. EVEN IT OUT: its average to the middle (0.5) and its spread (standard
 *      deviation) to SPREAD. A dark or a washed-out picture then shades as
 *      much as any other: one tuned strength means the same on all.
 *   4. Its SLOPE: how fast the grey changes across and down (the next texel
 *      minus the one before, wrapping). Red = the grey, green and blue = the
 *      two slopes (0.5 = flat), alpha unused.
 *   5. Its MIPMAPS: copies each half the size (each texel the average of four),
 *      for faces seen far off or at a slant; worked out here on the CPU
 *      rather than by the GPU, so array textures need nothing more of it.
 * The texels of every layer and level go up in one transfer buffer.
 *
 * MISSING PICTURES are never an error: the layer is left flat (the middle
 * grey: no shade, no slope) and its bit in detail_loaded stays clear, which
 * the pass turns into "skip this detail" for the shader.
 *
 * MEMORY. Loading allocates (the decoded picture, the layer's texels, the
 * transfer buffer) and frees it all before returning: it runs once, at the
 * first 3D frame, never in the game loop. The texture itself (about 5.6 MB
 * a layer with its mipmaps) is OWNED by the Depth3 until depth3_shutdown.
 * ============================================================================= */
#include "game/depth3d/depth3d_detail.h"

#include "render/texture.h"   /* texture_decode: PNG -> RGBA bytes */

/* Step 3's target spread: four standard deviations either side of the middle
 * fit in 0..1, so only rare texels are clipped. */
#define SPREAD 0.125f
/* Step 4: a slope of 1 grey step per texel would be 0.5 + SLOPE_GAIN; the
 * shader's 'detail_bump' scales the relief, this only fits it in a byte. */
#define SLOPE_GAIN 2.0f

enum { FLAT = 128 };   /* the middle grey and "no slope" as a byte */

/* Texel levels of a square 'size' wide: size, size / 2 ... 1. */
static Uint32 level_count(Uint32 size)
{
    Uint32 levels = 1;
    while ((size >> levels) > 0) levels++;
    return levels;
}

/* Bytes of one layer with all its levels (4 bytes a texel). */
static size_t layer_bytes(Uint32 size)
{
    size_t bytes = 0;
    for (Uint32 s = size; s > 0; s >>= 1) bytes += (size_t)s * s * 4u;
    return bytes;
}

static SDL_GPUTexture *make_array(SDL_GPUDevice *gpu, Uint32 size, Uint32 layers)
{
    const SDL_GPUTextureCreateInfo info = {
        .type = SDL_GPU_TEXTURETYPE_2D_ARRAY, .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
        .usage = SDL_GPU_TEXTUREUSAGE_SAMPLER, .width = size, .height = size,
        .layer_count_or_depth = layers, .num_levels = level_count(size), .sample_count = SDL_GPU_SAMPLECOUNT_1,
    };
    return SDL_CreateGPUTexture(gpu, &info);
}

/* Copies 'bytes' (every layer, each with all its levels, one after the
 * other as fill_layer laid them out) into 'texture' and waits for nothing:
 * SDL keeps the transfer buffer alive until the GPU has copied it. */
static bool upload(SDL_GPUDevice *gpu, SDL_GPUTexture *texture, const Uint8 *bytes, Uint32 size, Uint32 layers)
{
    const size_t total = layer_bytes(size) * layers;
    const SDL_GPUTransferBufferCreateInfo tb_info = { .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = (Uint32)total };
    SDL_GPUTransferBuffer *tb = SDL_CreateGPUTransferBuffer(gpu, &tb_info);
    if (tb == NULL) return false;
    void *mapped = SDL_MapGPUTransferBuffer(gpu, tb, false);
    SDL_GPUCommandBuffer *cmd = mapped != NULL ? SDL_AcquireGPUCommandBuffer(gpu) : NULL;
    if (cmd == NULL) {
        if (mapped != NULL) SDL_UnmapGPUTransferBuffer(gpu, tb);
        SDL_ReleaseGPUTransferBuffer(gpu, tb);
        return false;
    }
    SDL_memcpy(mapped, bytes, total);
    SDL_UnmapGPUTransferBuffer(gpu, tb);
    SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(cmd);
    Uint32 offset = 0;
    for (Uint32 layer = 0; layer < layers; layer++) {
        Uint32 level = 0;
        for (Uint32 s = size; s > 0; s >>= 1, level++) {
            const SDL_GPUTextureTransferInfo src = { .transfer_buffer = tb, .offset = offset };
            const SDL_GPUTextureRegion dst = {
                .texture = texture, .mip_level = level, .layer = layer, .w = s, .h = s, .d = 1,
            };
            SDL_UploadToGPUTexture(copy, &src, &dst, false);
            offset += s * s * 4u;
        }
    }
    SDL_EndGPUCopyPass(copy);
    SDL_SubmitGPUCommandBuffer(cmd);
    SDL_ReleaseGPUTransferBuffer(gpu, tb);
    return true;
}

bool depth3_detail_init(Depth3 *d)
{
    const SDL_GPUSamplerCreateInfo info = {
        .min_filter = SDL_GPU_FILTER_LINEAR, .mag_filter = SDL_GPU_FILTER_LINEAR,
        .mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR,
        .address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
        .address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
        .address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
        .max_lod = 1000.0f,
        .enable_anisotropy = true, .max_anisotropy = 8.0f,   /* sharp on floors seen at a slant */
    };
    d->detail_sampler = SDL_CreateGPUSampler(d->gpu, &info);
    d->detail_map = make_array(d->gpu, 1, 1);
    d->detail_count = 1;
    d->detail_loaded = 0;
    const Uint8 flat[4] = { FLAT, FLAT, FLAT, 255 };
    if (d->detail_sampler == NULL || d->detail_map == NULL || !upload(d->gpu, d->detail_map, flat, 1, 1)) {
        SDL_Log("depth3: the flat detail texture failed: %s", SDL_GetError());
        return false;
    }
    return true;
}

void depth3_detail_release(Depth3 *d)
{
    if (d->detail_map != NULL) SDL_ReleaseGPUTexture(d->gpu, d->detail_map);
    if (d->detail_sampler != NULL) SDL_ReleaseGPUSampler(d->gpu, d->detail_sampler);
    d->detail_map = NULL;
    d->detail_sampler = NULL;
    d->detail_count = 0;
    d->detail_loaded = 0;
}

static Uint8 to_byte(float v)
{
    return (Uint8)(SDL_clamp(v, 0.0f, 1.0f) * 255.0f + 0.5f);
}

/* Steps 1 to 4 for one picture into 'grey' (size x size floats, a scratch
 * array) and level 0 of 'out'. False: no such picture (logged by the decoder). */
static bool read_picture(const char *path, Uint32 size, float *grey, Uint8 *out)
{
    TexturePixels px;
    if (!texture_decode(&px, path)) return false;
    const int w = px.width, h = px.height;
    /* Step 2: the grey at each texel of the square, from the nearest texel
     * of the picture (a picture made at the size, as they are, maps 1 to 1). */
    double sum = 0.0, sum_sq = 0.0;
    for (Uint32 y = 0; y < size; y++) {
        for (Uint32 x = 0; x < size; x++) {
            const int sx = (int)((Uint64)x * (Uint64)w / size), sy = (int)((Uint64)y * (Uint64)h / size);
            const Uint8 *p = &px.pixels[((size_t)sy * (size_t)w + (size_t)sx) * 4u];
            const float g = (0.299f * (float)p[0] + 0.587f * (float)p[1] + 0.114f * (float)p[2]) / 255.0f;
            grey[y * size + x] = g;
            sum += g;
            sum_sq += (double)g * g;
        }
    }
    texture_pixels_free(&px);
    /* Step 3: even out. */
    const double n = (double)size * size;
    const float mean = (float)(sum / n);
    const float deviation = (float)SDL_sqrt(SDL_max(sum_sq / n - (sum / n) * (sum / n), 1e-8));
    const float gain = SPREAD / deviation;
    for (Uint32 i = 0; i < size * size; i++) grey[i] = SDL_clamp(0.5f + (grey[i] - mean) * gain, 0.0f, 1.0f);
    /* Step 4: the slopes, wrapping round the edges (the picture repeats). */
    for (Uint32 y = 0; y < size; y++) {
        for (Uint32 x = 0; x < size; x++) {
            const Uint32 l = (x + size - 1) % size, r = (x + 1) % size;
            const Uint32 u = (y + size - 1) % size, dn = (y + 1) % size;
            const float across = (grey[y * size + r] - grey[y * size + l]) * 0.5f;
            const float down = (grey[dn * size + x] - grey[u * size + x]) * 0.5f;
            Uint8 *t = &out[(y * size + x) * 4u];
            t[0] = to_byte(grey[y * size + x]);
            t[1] = to_byte(0.5f + across * SLOPE_GAIN);
            t[2] = to_byte(0.5f + down * SLOPE_GAIN);
            t[3] = 255;
        }
    }
    return true;
}

/* Step 5: each level after the first, from the one before (2 x 2 averages). */
static void make_levels(Uint8 *layer, Uint32 size)
{
    Uint8 *above = layer;
    for (Uint32 s = size >> 1; s > 0; s >>= 1) {
        Uint8 *below = above + (size_t)(s * 2) * (s * 2) * 4u;
        for (Uint32 y = 0; y < s; y++) {
            for (Uint32 x = 0; x < s; x++) {
                for (int c = 0; c < 4; c++) {
                    const Uint32 w = s * 2;
                    const unsigned total = above[((y * 2) * w + x * 2) * 4u + (Uint32)c] +
                                           above[((y * 2) * w + x * 2 + 1) * 4u + (Uint32)c] +
                                           above[((y * 2 + 1) * w + x * 2) * 4u + (Uint32)c] +
                                           above[((y * 2 + 1) * w + x * 2 + 1) * 4u + (Uint32)c];
                    below[(y * s + x) * 4u + (Uint32)c] = (Uint8)((total + 2u) / 4u);
                }
            }
        }
        above = below;
    }
}

int depth3_load_details(Depth3 *d, const char *const *paths, int count)
{
    if (d->gpu == NULL || d->collecting || paths == NULL) return 0;
    count = SDL_clamp(count, 0, DEPTH3_MAX_DETAILS);
    if (count == 0) return 0;
    const Uint64 start = SDL_GetTicksNS();   /* for the log: what loading cost */
    const Uint32 size = DEPTH3_DETAIL_SIZE;
    const size_t per_layer = layer_bytes(size);
    Uint8 *texels = SDL_malloc(per_layer * (size_t)count);       /* OWNED here: freed below */
    float *grey = SDL_malloc((size_t)size * size * sizeof *grey); /* scratch, freed below */
    if (texels == NULL || grey == NULL) {
        SDL_free(texels);
        SDL_free(grey);
        return 0;
    }
    Uint32 loaded = 0;
    int found = 0;
    for (int i = 0; i < count; i++) {
        Uint8 *layer = texels + per_layer * (size_t)i;
        if (paths[i] != NULL && read_picture(paths[i], size, grey, layer)) {
            loaded |= 1u << i;
            found++;
            make_levels(layer, size);
        } else {
            SDL_memset(layer, FLAT, per_layer);   /* flat: no shade, no slope (alpha unused) */
        }
    }
    SDL_free(grey);
    if (found > 0) {
        SDL_GPUTexture *texture = make_array(d->gpu, size, (Uint32)count);
        if (texture != NULL && upload(d->gpu, texture, texels, size, (Uint32)count)) {
            /* The new pictures replace the flat one. */
            if (d->detail_map != NULL) SDL_ReleaseGPUTexture(d->gpu, d->detail_map);
            d->detail_map = texture;
            d->detail_count = count;
            d->detail_loaded = loaded;
        } else {
            SDL_Log("depth3: the detail texture failed: %s", SDL_GetError());
            if (texture != NULL) SDL_ReleaseGPUTexture(d->gpu, texture);
            found = 0;
        }
    }
    SDL_free(texels);
    SDL_Log("depth3: %d of %d detail pictures loaded in %.0f ms (the rest are drawn flat)", found, count,
            (double)(SDL_GetTicksNS() - start) / 1e6);
    return found;
}
