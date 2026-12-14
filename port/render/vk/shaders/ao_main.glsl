// Ambient occlusion (ao.frag, and render_gl.c's ao_fs through ao_main_glsl: the one code): camera space rebuilt from
// the GTE's projection. Drawn at 1/u_div of the target each way (2 from 1080 lines, render_ao_div), each pixel from
// the target's pixel at its corner. Twelve taps over a disc of u_ao.z GTE units around the pixel, turned by a 4x4
// pattern (the blur removes it); a tap occludes by how far it rises over the pixel's plane, fading with distance.
// A tap reads the distances at the size that keeps it near the taps of the pixels around (Scalable Ambient
// Obscurance: a size smaller for each doubling of its offset past 8 pixels; the distance of a pixel within the 2^m
// around the tap's, at the tap's own place).
// Wants: last(m), the last pixel of size m; z_texel(q, m), the distances' pixel q of size m.
//
// camera space at the largest size's pixel q, at distance z: the target's pixel's centre through the GTE's projection
// (its screen x scaled by the width over 4:3's), x = (tp.x * k.x + k.z) * z, y = (tp.y * k.y + k.w) * z
vec4 view_k() {
    return vec4(u_cam.w * u_geo.x / u_geo.z, -u_geo.y / u_geo.w,
               (1.0 - u_cam.w) * 0.5 * u_geo.x - u_cam.y, u_geo.y - u_cam.z) / u_cam.x;
}
vec3 view_at(ivec2 q, float z, vec4 k) {
    vec2 tp = vec2(min(q * u_div, ivec2(u_geo.zw) - 1)) + 0.5;
    return vec3((tp * k.xy + k.zw) * z, z);
}
vec3 view_at0(ivec2 q, vec4 k) { return view_at(q, ao_z_unpack(z_texel(q, 0).rgb) * u_ao.y, k); }
const int bayer[16] = int[16](0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5);
void ao_main(ivec2 hp) {
    ivec2 hi = last(0);
    vec4 c = z_texel(hp, 0);
    float zf = ao_z_unpack(c.rgb);
    if (zf >= 1.0) { o_color = vec4(1.0, c.rgb); return; }
    vec4 K = view_k();
    vec3 P = view_at(hp, zf * u_ao.y, K);
    vec3 l = view_at0(max(hp - ivec2(1, 0), ivec2(0)), K), r = view_at0(min(hp + ivec2(1, 0), hi), K);
    vec3 b = view_at0(max(hp - ivec2(0, 1), ivec2(0)), K), t = view_at0(min(hp + ivec2(0, 1), hi), K);
    vec3 dx = abs(r.z - P.z) < abs(P.z - l.z) ? r - P : P - l;
    vec3 dy = abs(t.z - P.z) < abs(P.z - b.z) ? t - P : P - b;
    vec3 N = normalize(cross(dx, dy));
    if (dot(N, P) > 0.0) N = -N;
    float R = u_ao.z;
    float rpx = R * u_cam.x / P.z * (u_geo.w / u_geo.y);
    if (rpx < 2.0) { o_color = vec4(1.0, c.rgb); return; }
    rpx = min(rpx, u_geo.w * 0.2) / float(u_div);
    int k = bayer[(hp.y & 3) * 4 + (hp.x & 3)];
    float a0 = float(k) / 16.0 * 6.2831853, jit = fract(float(k) * 0.618034);
    // each tap turned 2.3999632 radians (the golden angle) from the last: its direction by one rotation, not a cos/sin
    vec2 dir = vec2(cos(a0), sin(a0));
    const mat2 turn = mat2(-0.7373688, 0.6754903, -0.6754903, -0.7373688);
    float occ = 0.0;
    for (int i = 0; i < 12; i++) {
        float s = (float(i) + jit) / 12.0;
        float len = rpx * (0.1 + 0.9 * s);
        ivec2 o = ivec2(floor(dir * len + 0.5));
        dir = turn * dir;
        int m = clamp(int(log2(max(len, 1.0))) - 3, 0, u_levels - 1);
        ivec2 q = clamp(hp + o, ivec2(0), hi);
        float z = ao_z_unpack(z_texel(min(q >> m, last(m)), m).rgb) * u_ao.y;
        vec3 v = view_at(q, z, K) - P;
        float vv = dot(v, v);
        float h = dot(v, N) * inversesqrt(vv + 1.0);
        occ += max(h - 0.1, 0.0) * max(0.0, 1.0 - vv / (R * R));
    }
    o_color = vec4(clamp(1.0 - occ / 12.0 * 3.0, 0.0, 1.0), c.rgb);
}
