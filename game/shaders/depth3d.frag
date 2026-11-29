// game/shaders/depth3d.frag: lighting for the depth-buffered 3D pass
// Runs once per pixel of every face. The colour is the surface's albedo
// lit by a soft sky light from above, a sun, and up to 16 point lights,
// plus the surface's own glow (emissive, may go above 1 for the bloom),
// faded into the fog with distance. A PATTERN number picks fine surface
// detail drawn here per pixel (no texture): panel seams, floor grating,
// flowing lava, rock, dust, hull plating, glowing glass, or the sky (the
// starry one of space, or a planet's: a gradient from the horizon to the
// zenith, the sun and a ringed planet). Output: HDR, not premultiplied
// (alpha is always 1: the pass is opaque).
#version 450

layout(location = 0) in vec3 v_world;
layout(location = 1) in vec3 v_normal;
layout(location = 2) in vec3 v_albedo;
layout(location = 3) in vec2 v_material;   // x: emissive strength, y: pattern

layout(location = 0) out vec4 out_color;

const int MAX_LIGHTS = 16;   // DEPTH3_MAX_LIGHTS in depth3d.h

// SDL_GPU's rule for SPIR-V: fragment-shader uniforms live in set 3.
// std140 layout: every member here is a vec4, so C can mirror it exactly.
layout(set = 3, binding = 0) uniform Scene {
    vec4 eye_time;         // xyz: the camera, w: seconds (animation)
    vec4 fog;              // rgb: fog colour, a: density per metre
    vec4 sun_dir;          // xyz: towards the sun (length 1), w: unused
    vec4 sun_color;        // rgb
    vec4 ambient;          // rgb: light from everywhere, a: how many point lights
    vec4 sky_up;           // rgb: extra ambient on faces that look up, a: unused
    vec4 planet;           // xyz: direction of the planet in the sky, w: its angular radius (radians)
    vec4 planet_color;     // rgb
    vec4 sky_kind;         // rgb: the zenith's colour (SKY_ATMOSPHERE), a: which sky (SKY_ constants)
    vec4 light_pos[MAX_LIGHTS];     // xyz, w: radius (metres)
    vec4 light_color[MAX_LIGHTS];   // rgb, a: unused
};

const float PATTERN_PLAIN   = 0.0;
const float PATTERN_PANELS  = 1.0;
const float PATTERN_GRATING = 2.0;
const float PATTERN_LAVA    = 3.0;
const float PATTERN_ROCK    = 4.0;
const float PATTERN_SKY     = 5.0;
const float PATTERN_STRIPES = 6.0;
const float PATTERN_SAND    = 7.0;
const float PATTERN_HULL    = 8.0;
const float PATTERN_GLASS   = 9.0;

const float SKY_SPACE      = 0.0;   // Depth3Sky in depth3d.h
const float SKY_ATMOSPHERE = 1.0;

// A cheap repeatable "random" number for a 2D cell or a 3D point.
float hash2(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float hash3(vec3 p) { return fract(sin(dot(p, vec3(127.1, 311.7, 74.7))) * 43758.5453); }

// Smooth value noise in 2D (for lava and rock).
float noise2(vec2 p)
{
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash2(i), hash2(i + vec2(1, 0)), u.x), mix(hash2(i + vec2(0, 1)), hash2(i + vec2(1, 1)), u.x), u.y);
}

// The face's two surface coordinates: the world position seen along the
// normal's strongest axis (a wall facing east uses z and y, a floor x and z).
vec2 surface_uv(vec3 p, vec3 n)
{
    vec3 a = abs(n);
    if (a.y >= a.x && a.y >= a.z) return p.xz;
    if (a.x >= a.z) return p.zy;
    return p.xy;
}

// 1 on a thin line where 'uv / size' crosses a whole number, 0 elsewhere,
// anti-aliased by the pixel's footprint (fwidth): lines stay one pixel
// crisp near and far, the "vector" detail of the look.
float grid_line(vec2 uv, float size, float width)
{
    vec2 g = uv / size;
    vec2 w = fwidth(g);
    vec2 d = abs(fract(g - 0.5) - 0.5) / max(w, vec2(1e-5));
    float line = 1.0 - min(min(d.x, d.y) / width, 1.0);
    return line;
}

// The sky: stars by direction, a faint band of nebula, and a planet.
vec3 sky(vec3 dir)
{
    vec3 color = vec3(0.004, 0.006, 0.014);
    // Stars: the direction quantised into small cells; a few cells hold a star.
    vec3 cell = floor(dir * 220.0);
    float h = hash3(cell);
    if (h > 0.9965) {
        float twinkle = 0.75 + 0.25 * sin(eye_time.w * (1.0 + 3.0 * hash3(cell + 7.0)) + h * 50.0);
        color += vec3(0.8, 0.85, 1.0) * (h - 0.9965) / 0.0035 * 2.5 * twinkle;
    }
    float band = exp(-pow(dir.y * 3.0 + dir.x * 1.2, 2.0));
    color += vec3(0.05, 0.02, 0.08) * band * (0.5 + noise2(dir.xz * 6.0));
    // The planet: a lit disc with a soft atmosphere round its edge.
    float cos_angle = dot(dir, normalize(planet.xyz));
    float angle = acos(clamp(cos_angle, -1.0, 1.0));
    float r = planet.w;
    if (angle < r) {
        // A point on the disc, lit from the sun's side.
        vec3 toward = normalize(planet.xyz);
        vec3 offset = (dir - toward * cos_angle) / max(sin(r), 1e-4);   // -1..1 across the disc
        float z = sqrt(max(0.0, 1.0 - dot(offset, offset)));
        vec3 normal = normalize(offset - toward * z);
        float lit = clamp(dot(normal, sun_dir.xyz) * 0.9 + 0.1, 0.0, 1.0);
        float bands = 0.75 + 0.25 * noise2(vec2(offset.y * 9.0, offset.x * 2.0 + offset.y * 3.0));
        color = planet_color.rgb * lit * bands;
    }
    float glow = exp(-max(angle - r, 0.0) * 40.0) * 0.6;
    color += planet_color.rgb * vec3(0.6, 0.8, 1.2) * glow * 0.35;
    return color;
}

// A planet's sky, looking along 'dir' (length 1): the fog colour at the
// horizon rising to the zenith's colour overhead, a ringed planet seen
// through the air, the sun's glow and disc, and haze along the horizon
// so far things, fogged to the same colour, meet the sky without a seam.
vec3 sky_atmosphere(vec3 dir)
{
    vec3 horizon = fog.rgb;
    float up = clamp(dir.y, 0.0, 1.0);
    vec3 color = mix(horizon, sky_kind.rgb, pow(up, 0.55));
    vec3 sun = sun_dir.xyz;
    float to_sun = max(dot(dir, sun), 0.0);
    // The air round the sun is warmer and brighter, low in the sky most.
    color += sun_color.rgb * (pow(to_sun, 6.0) * 0.18 + pow(to_sun, 40.0) * 0.25) * (1.0 - 0.5 * up);

    // The planet: a sphere one unit away (only directions matter), radius
    // sin(angular radius). Where along 'dir' its surface and its ring plane are.
    vec3 c = normalize(planet.xyz);
    float r = sin(planet.w);
    float along = dot(dir, c);
    float disc = along * along - (1.0 - r * r);   // > 0: the ray meets the sphere
    float t_sphere = along - sqrt(max(disc, 0.0));
    float air = mix(0.45, 0.85, smoothstep(0.0, 0.5, dir.y));   // how much of it shows through the air
    if (planet.w > 0.0 && along > 0.0) {
        float edge = smoothstep(0.0, max(fwidth(disc) * 1.5, 1e-6), disc);
        if (edge > 0.0) {
            vec3 n = (dir * t_sphere - c) / r;   // the surface's normal
            float lit = clamp(dot(n, sun) * 1.1 + 0.05, 0.0, 1.0);
            vec3 ring_axis = normalize(vec3(0.28, 1.0, -0.22));
            float lat = dot(n, ring_axis);
            float bands = 0.72 + 0.18 * sin(lat * 23.0 + noise2(vec2(lat * 6.0, n.x * 2.0)) * 3.0)
                        + 0.10 * noise2(vec2(lat * 40.0, n.z * 3.0));
            vec3 body = planet_color.rgb * bands * lit * 1.4;
            color = mix(color, color * 0.75 + body * air, edge);
        }
        // The rings: a flat band 1.35..2.35 radii round it, across the ring axis.
        vec3 axis = normalize(vec3(0.28, 1.0, -0.22));
        float dn = dot(dir, axis);
        float t_ring = dot(c, axis) / (abs(dn) > 1e-5 ? dn : 1e-5);
        float rr = length(dir * t_ring - c) / r;
        bool behind = disc > 0.0 && t_ring > t_sphere;
        if (t_ring > 0.0 && rr > 1.35 && rr < 2.35 && !behind) {
            float density = 0.55 + 0.45 * noise2(vec2(rr * 22.0, 0.5));
            density *= smoothstep(1.35, 1.45, rr) * (1.0 - smoothstep(2.2, 2.35, rr));
            density *= 1.0 - 0.8 * smoothstep(0.03, 0.0, abs(rr - 1.85));   // a gap
            vec3 ring = mix(planet_color.rgb, vec3(1.0, 0.9, 0.8), 0.4) * 0.8;
            color = mix(color, color * 0.8 + ring * air, density * 0.7);
        }
    }
    // The sun's disc, bright enough to bloom.
    float sun_angle = acos(clamp(dot(dir, sun), -1.0, 1.0));
    float sun_disc = 1.0 - smoothstep(0.018, 0.024, sun_angle);
    color = mix(color, sun_color.rgb * vec3(1.0, 0.9, 0.7) * 5.0, sun_disc);
    // Haze along the horizon; below it, the horizon colour.
    color = mix(horizon, color, smoothstep(-0.01, 0.12, dir.y));
    return color;
}

void main()
{
    vec3 n = normalize(v_normal);
    vec3 albedo = v_albedo;
    float emissive = v_material.x;
    float pattern = floor(v_material.y + 0.5);
    vec3 to_eye = eye_time.xyz - v_world;
    float dist = length(to_eye);

    if (pattern == PATTERN_SKY) {
        vec3 dir = normalize(-to_eye);
        out_color = vec4(sky_kind.a > 0.5 ? sky_atmosphere(dir) : sky(dir), 1.0);
        return;
    }

    vec2 uv = surface_uv(v_world, n);
    float glow_mod = 1.0;
    if (pattern == PATTERN_PANELS) {
        // Wall panels 2 m wide and 1 m high, each a slightly different
        // shade, with thin dark seams and a small bright rivet line.
        vec2 cell = floor(uv / vec2(2.0, 1.0));
        albedo *= 0.88 + 0.24 * hash2(cell);
        albedo *= 1.0 - 0.6 * grid_line(uv / vec2(2.0, 1.0), 1.0, 1.2);
        albedo *= 1.0 - 0.25 * grid_line(uv / vec2(0.5, 4.0), 1.0, 0.8);   // faint ribs: every half metre across, every 4 m up
    } else if (pattern == PATTERN_GRATING) {
        // Floor plates 1 m square with seams, and a fine grating on every other one.
        vec2 cell = floor(uv);
        float plate = hash2(cell);
        albedo *= 0.85 + 0.25 * plate;
        albedo *= 1.0 - 0.7 * grid_line(uv, 1.0, 1.5);
        if (mod(cell.x + cell.y, 2.0) < 0.5) albedo *= 1.0 - 0.3 * grid_line(uv, 0.125, 0.8);
    } else if (pattern == PATTERN_LAVA) {
        // Slow flowing noise: crust (dark) over bright molten cracks.
        float t = eye_time.w;
        float flow = noise2(uv * 0.6 + vec2(t * 0.05, t * 0.03)) * 0.6 + noise2(uv * 1.7 - vec2(t * 0.11, 0.0)) * 0.4;
        float hot = smoothstep(0.35, 0.75, flow);
        glow_mod = 0.25 + 1.6 * hot;
        albedo *= 0.3 + 0.7 * hot;
    } else if (pattern == PATTERN_ROCK) {
        float k = noise2(uv * 1.3) * 0.6 + noise2(uv * 5.1) * 0.3 + noise2(uv * 17.0) * 0.1;
        albedo *= 0.6 + 0.7 * k;
    } else if (pattern == PATTERN_STRIPES) {
        // Hazard stripes: diagonal bands.
        float s = step(0.5, fract((uv.x + uv.y) * 1.25));
        albedo = mix(albedo, vec3(0.06, 0.06, 0.07), s);
    } else if (pattern == PATTERN_SAND) {
        // Dust: broad mottling and grain; on ground that looks up, ripples
        // the wind left, fading out where they would shimmer (far away).
        float k = noise2(uv * 0.23) * 0.5 + noise2(uv * 1.9) * 0.3 + noise2(uv * 9.0) * 0.2;
        albedo *= 0.78 + 0.42 * k;
        float phase = uv.x * 3.2 + uv.y * 1.1 + noise2(uv * 0.4) * 5.0;
        float fade = clamp(1.0 - fwidth(phase) * 0.8, 0.0, 1.0) * smoothstep(0.6, 0.9, n.y);
        albedo *= 1.0 + 0.09 * sin(phase) * fade;
    } else if (pattern == PATTERN_HULL) {
        // Painted plates 3 x 1.5 m, each a shade apart, thin dark seams, and
        // an orange band of paint along the walls a metre up.
        vec2 cell = floor(uv / vec2(3.0, 1.5));
        albedo *= 0.92 + 0.12 * hash2(cell);
        albedo *= 1.0 - 0.55 * grid_line(uv / vec2(3.0, 1.5), 1.0, 1.2);
        float band = step(0.85, v_world.y) * step(v_world.y, 1.2) * step(abs(n.y), 0.5);
        albedo = mix(albedo, vec3(0.85, 0.38, 0.10), band);
    } else if (pattern == PATTERN_GLASS) {
        // Glass in a dark frame every metre; the glow ripples a little.
        float frame = grid_line(uv, 1.0, 2.0);
        glow_mod = (0.75 + 0.25 * noise2(uv * 1.5 + vec2(eye_time.w * 0.2, 0.0))) * (1.0 - 0.9 * frame);
        albedo *= 1.0 - 0.7 * frame;
    }

    // Light: ambient (more on faces that look up), the sun, the point lights.
    vec3 light = ambient.rgb + sky_up.rgb * clamp(n.y * 0.5 + 0.5, 0.0, 1.0);
    light += sun_color.rgb * max(dot(n, sun_dir.xyz), 0.0);
    int count = int(ambient.a + 0.5);
    for (int i = 0; i < MAX_LIGHTS; i++) {
        if (i >= count) break;
        vec3 d = light_pos[i].xyz - v_world;
        float len = length(d);
        float fall = clamp(1.0 - len / light_pos[i].w, 0.0, 1.0);
        light += light_color[i].rgb * fall * fall * max(dot(n, d / max(len, 1e-4)), 0.0);
    }
    vec3 color = albedo * light + albedo * emissive * glow_mod;

    // Fog: what is far away fades into the fog's colour (exponential).
    float clear = exp(-fog.a * dist);
    color = mix(fog.rgb, color, clear);
    out_color = vec4(color, 1.0);
}
