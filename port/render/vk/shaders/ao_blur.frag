#version 450
#extension GL_GOOGLE_include_directive : require
// The occlusion blurred along its rows over 4 pixels of about its own distance (the apply pass blurs the columns):
// render_gl.c's ao_blur_fs, the same code in GL's rows (ao.frag says how). Out: as the occlusion (rgba)
#include "quad.glsl"
#include "ao_z.glsl"

#define u_max pc.i.xy   // the occlusion's last pixel (this pass's too)

layout(location = 0) in vec2 v_uv;
layout(set = 0, binding = 1) uniform sampler2D u_ao_tex;
layout(location = 0) out vec4 o_color;
void main() {
    int y = int(gl_FragCoord.y), x = int(gl_FragCoord.x); // (the rows are the same in both)
    vec4 c = texelFetch(u_ao_tex, ivec2(x, y), 0);
    float z0 = ao_z_unpack(c.gba), sum = 0.0, wsum = 0.0;
    for (int i = -2; i < 2; i++) {
        vec4 a = texelFetch(u_ao_tex, ivec2(clamp(x + i, 0, u_max.x), y), 0);
        float w = abs(ao_z_unpack(a.gba) - z0) < 0.05 * z0 ? 1.0 : 0.0;
        sum += a.r * w;
        wsum += w;
    }
    o_color = vec4(wsum > 0.0 ? sum / wsum : c.r, c.gba);
}
