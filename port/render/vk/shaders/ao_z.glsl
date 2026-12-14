// The occlusion's distance (over far, 0..1) in three bytes of its RGBA8 target: render_gl.c's AO_Z_PACK
vec3 ao_z_pack(float v) {
    v = clamp(v, 0.0, 1.0) * 16777215.0;
    return vec3(floor(v / 65536.0), mod(floor(v / 256.0), 256.0), mod(floor(v), 256.0)) / 255.0;
}
float ao_z_unpack(vec3 c) { return dot(floor(c * 255.0 + 0.5), vec3(65536.0, 256.0, 1.0)) / 16777215.0; }
