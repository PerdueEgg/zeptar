#version 450
#extension GL_GOOGLE_include_directive : require
// The occlusion's distances, the next size: each pixel one of its 2x2 in the last (by a rotated grid, so the four
// alternate over the picture: Scalable Ambient Obscurance), not their mean, so it is always a distance a surface has.
// render_gl.c's ao_down_fs, the same code in GL's rows (ao.frag says how).
#include "quad.glsl"
#include "ao_z.glsl"

#define u_hi pc.i.xy   // the last size's last pixel
#define out_h pc.i.z   // this pass's height

layout(location = 0) in vec2 v_uv;
layout(set = 0, binding = 1) uniform sampler2D u_z_tex; // the last size
layout(location = 0) out vec4 o_color;
void main() {
    ivec2 hp = ivec2(int(gl_FragCoord.x), out_h - 1 - int(gl_FragCoord.y));
    ivec2 q = ao_z_down(hp, u_hi);
    o_color = texelFetch(u_z_tex, ivec2(q.x, u_hi.y - q.y), 0);
}
