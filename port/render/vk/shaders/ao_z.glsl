// The occlusion's distance (over far, 0..1) in three bytes of its RGBA8 target: render_gl.c's AO_Z_PACK
vec3 ao_z_pack(float v) {
    v = clamp(v, 0.0, 1.0) * 16777215.0;
    return vec3(floor(v / 65536.0), mod(floor(v / 256.0), 256.0), mod(floor(v), 256.0)) / 255.0;
}
float ao_z_unpack(vec3 c) { return dot(floor(c * 255.0 + 0.5), vec3(65536.0, 256.0, 1.0)) / 16777215.0; }
// The occlusion's distances, the next size (ao_down): the last size's pixel a pixel takes, one of its 2x2 by a rotated
// grid (the last size's last pixel hi), in GL's rows
ivec2 ao_z_down(ivec2 p, ivec2 hi) { return min(p * 2 + ivec2((p.y & 1) ^ 1, (p.x & 1) ^ 1), hi); }
