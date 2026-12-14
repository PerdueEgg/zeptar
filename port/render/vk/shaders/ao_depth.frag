#version 450
#extension GL_GOOGLE_include_directive : require
// The occlusion's distances, their largest size: the 3D's depth at 1/u_div the target's size each way, each pixel
// from the target's pixel at its corner, as its distance over far in three bytes (ao_z.glsl; 1: nothing drawn).
// render_gl.c's ao_depth_fs, the same code in GL's rows (ao.frag says how).
#include "quad.glsl"
#include "ao_z.glsl"

#define u_nf pc.c.xy   // near, far
#define u_div pc.i.x   // the target's pixels to one of this pass's, each way
#define u_hi pc.i.yz   // the target's last pixel
#define out_h pc.i.w   // this pass's height

layout(location = 0) in vec2 v_uv;
layout(set = 0, binding = 1) uniform sampler2D u_depth_tex; // the scene's depth (vk_backend.c's copy, R32F)
layout(location = 0) out vec4 o_color;
void main() {
    ivec2 hp = ivec2(int(gl_FragCoord.x), out_h - 1 - int(gl_FragCoord.y));
    ivec2 p = min(hp * u_div, u_hi);
    float d = texelFetch(u_depth_tex, ivec2(p.x, u_hi.y - p.y), 0).r;
    float n = u_nf.x, f = u_nf.y;
    float z = d >= 1.0 ? 1.0 : 2.0 * n / ((f + n) - (d * 2.0 - 1.0) * (f - n));
    o_color = vec4(ao_z_pack(z), 1.0);
}
