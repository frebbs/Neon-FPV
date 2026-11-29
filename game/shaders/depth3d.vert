// game/shaders/depth3d.vert: the depth-buffered 3D pass (game/depth3d/depth3d.h)
// Runs once per vertex. Moves a point of the WORLD (metres, x east, y up,
// z north) into clip space with the camera's view-projection matrix, and
// passes the world position, the normal and the material on to the
// fragment shader, which does the lighting per pixel. It also finds the
// point on the SUN's shadow map (depth3d_shadow.c), moved a little out along
// its normal first so a lit face never shadows itself.
#version 450

layout(location = 0) in vec3 in_position;   // Depth3Vertex.x/y/z
layout(location = 1) in vec3 in_normal;     // Depth3Vertex.nx/ny/nz (length 1, pointing out of the face)
layout(location = 2) in vec3 in_albedo;     // Depth3Vertex.r/g/b: the surface's own colour
layout(location = 3) in vec3 in_material;   // Depth3Vertex.emissive, pattern, see_through

layout(location = 0) out vec3 v_world;
layout(location = 1) out vec3 v_normal;
layout(location = 2) out vec3 v_albedo;
layout(location = 3) out vec3 v_material;
layout(location = 4) out vec3 v_shadow;     // on the NEAR shadow map: x, y -1..1 across it, z its depth 0..1
layout(location = 5) out vec3 v_shadow_far; // the same on the FAR one

// SDL_GPU's rule for SPIR-V: vertex-shader uniforms live in set 1.
// VertexUniforms in depth3d.c, member for member.
layout(set = 1, binding = 0) uniform Uniforms {
    mat4 view_projection;
    mat4 sun_matrix[2];   // the near and the far shadow map (DEPTH3_SHADOW_CASCADES)
    vec4 shadow_bias;     // x, y: metres out along the normal, for the near and the far map
};

void main()
{
    v_world = in_position;
    v_normal = in_normal;
    v_albedo = in_albedo;
    v_material = in_material;
    v_shadow = (sun_matrix[0] * vec4(in_position + in_normal * shadow_bias.x, 1.0)).xyz;
    v_shadow_far = (sun_matrix[1] * vec4(in_position + in_normal * shadow_bias.y, 1.0)).xyz;
    gl_Position = view_projection * vec4(in_position, 1.0);
}
