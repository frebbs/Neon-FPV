// game/shaders/depth3d.vert: the depth-buffered 3D pass (game/depth3d/depth3d.h)
// Runs once per vertex. Moves a point of the WORLD (metres, x east, y up,
// z north) into clip space with the camera's view-projection matrix, and
// passes the world position, the normal and the material on to the
// fragment shader, which does the lighting per pixel.
#version 450

layout(location = 0) in vec3 in_position;   // Depth3Vertex.x/y/z
layout(location = 1) in vec3 in_normal;     // Depth3Vertex.nx/ny/nz (length 1, pointing out of the face)
layout(location = 2) in vec3 in_albedo;     // Depth3Vertex.r/g/b: the surface's own colour
layout(location = 3) in vec2 in_material;   // Depth3Vertex.emissive, pattern

layout(location = 0) out vec3 v_world;
layout(location = 1) out vec3 v_normal;
layout(location = 2) out vec3 v_albedo;
layout(location = 3) out vec2 v_material;

// SDL_GPU's rule for SPIR-V: vertex-shader uniforms live in set 1.
layout(set = 1, binding = 0) uniform Uniforms {
    mat4 view_projection;
};

void main()
{
    v_world = in_position;
    v_normal = in_normal;
    v_albedo = in_albedo;
    v_material = in_material;
    gl_Position = view_projection * vec4(in_position, 1.0);
}
