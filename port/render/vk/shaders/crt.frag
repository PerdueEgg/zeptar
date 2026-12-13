#version 450
#extension GL_GOOGLE_include_directive : require
// The CRT filter at present (vk_backend.c's vk_present; crt.glsl, render_gl.c's crt_fs builds the same code). Every
// image here is top row first and gl_FragCoord counts from the top, as crt.glsl wants.
#include "quad.glsl"

layout(location = 0) in vec2 v_uv;
layout(set = 0, binding = 1) uniform sampler2D u_image;
layout(location = 0) out vec4 o_color;

#define CRT_A pc.a
#define CRT_B pc.b
#define CRT_GRID pc.c.xy
#define CRT_OUT pc.c.zw

vec3 crt_tex(vec2 uv) {
    return texture(u_image, uv).rgb;
}
vec2 crt_tex_size() {
    return vec2(textureSize(u_image, 0));
}

#include "crt.glsl"

void main() {
    o_color = vec4(crt_shade(gl_FragCoord.xy - vec2(pc.i.xy)), 1.0);
}
