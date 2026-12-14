#version 450
#extension GL_GOOGLE_include_directive : require
// Ambient occlusion from the occlusion's distances (ao_depth, ao_down): render_gl.c's ao_fs, the same code in GL's
// rows. Out: the occlusion (r) and the pixel's distance over far in three bytes (gba, ao_z.glsl).
// GL's window coordinates count rows from the bottom; Vulkan's from the top. This pass works in GL's, as render_gl.c's
// does, so its noise, blur and pattern land on the same pixels: every pixel here is in GL's rows, and z_at reads a
// size of the distances (top row first, from the top left) at a pixel given in GL's rows.
#include "quad.glsl"
#include "ao_z.glsl"

#define u_cam pc.a      // H, ofs_x, ofs_y, wide
#define u_geo pc.b      // the logical screen w, h; the target w, h
#define u_ao pc.c       // near, far, radius (GTE units)
#define u_div pc.i.x    // the target's pixels to one of this pass's, each way
#define u_zs pc.i.yz    // the distances' largest size (this pass's)
#define u_levels pc.i.w // the distances' sizes (RENDER_AO_LEVELS)

layout(location = 0) in vec2 v_uv;
layout(set = 0, binding = 1) uniform sampler2D u_z_tex; // the distances, every size (a mip level each)
layout(location = 0) out vec4 o_color;
ivec2 last(int m) { return max(u_zs >> m, ivec2(1)) - 1; }
vec4 z_texel(ivec2 q, int m) { return texelFetch(u_z_tex, ivec2(q.x, last(m).y - q.y), m); }
#include "ao_main.glsl"
void main() { ao_main(ivec2(int(gl_FragCoord.x), u_zs.y - 1 - int(gl_FragCoord.y))); }
