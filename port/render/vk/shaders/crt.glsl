// The CRT filter (docs/M2_FEATURES.md, "CRT filter"): the finished picture (the 3D and the game's 2D, the HUD) drawn
// into the window as a tube shows it. One pass, shared by both backends: crt.frag includes it for Vulkan, and
// render_gl.c builds it in from this same file (CMake writes it into gen/crt_glsl.h as a C string), so the two cannot
// drift. Written for the port (MIT), after the ideas of Timothy Lottes' public-domain CRT shader (each game line a
// beam, Gaussian across it; a phosphor mask; a barrel-curved tube), which holyland, citadel and verdite1 carry too.
//
// What the includer gives:
//   vec3 crt_tex(vec2 uv)   the picture, filtered (bilinear), uv 0,0 at its top left
//   vec2 crt_tex_size()     its size in texels
//   CRT_OUT                 vec2: the picture's rectangle in the window, in pixels
//   CRT_GRID                vec2: the game's columns and lines (240: the beams follow the game, not the window)
//   CRT_A                   vec4: scanlines, mask, curvature, glow (0..1)
//   CRT_B                   vec4: the mask's kind (0 aperture grille, 1 slot mask, 2 shadow mask), vignette (0..1),
//                           the beam's softness along the line (game columns), a mask stripe's width (pixels)
// and calls crt_shade(px) with px the fragment's centre in the rectangle, in pixels from its top left.

// light adds up in linear values; gamma 2 is close enough to the display's and costs a multiply
vec3 crt_lin(vec3 c) {
    return c * c;
}
vec3 crt_disp(vec3 c) {
    return sqrt(clamp(c, 0.0, 1.0));
}

// one game line's colour at u: three taps along the line (the beam's softness), and when the picture has several rows
// to a line (a high internal resolution) the line's upper and lower quarter, so no row of it is skipped
vec3 crt_line(float u, float v, float du, float dv) {
    vec3 c;
    if (dv > 0.0) {
        c = (crt_tex(vec2(u, v - dv)) + crt_tex(vec2(u, v + dv))) * 0.25 +
            (crt_tex(vec2(u - du, v - dv)) + crt_tex(vec2(u + du, v - dv)) + crt_tex(vec2(u - du, v + dv)) +
             crt_tex(vec2(u + du, v + dv))) * 0.125;
    } else {
        c = crt_tex(vec2(u, v)) * 0.5 + (crt_tex(vec2(u - du, v)) + crt_tex(vec2(u + du, v))) * 0.25;
    }
    return crt_lin(c);
}

vec3 crt_shade(vec2 px) {
    vec2 size = CRT_OUT;
    vec2 uv = px / size;
    float curvature = CRT_A.z;

    // the tube: a barrel, each axis bent by the other's distance from the middle (Lottes' warp at curvature 0.5)
    if (curvature > 0.0) {
        vec2 c = uv * 2.0 - 1.0;
        c *= 1.0 + vec2(c.y * c.y, c.x * c.x) * vec2(0.0625, 0.0833) * curvature;
        uv = c * 0.5 + 0.5;
    }
    // its edge: rounded corners with a curved tube, a pixel's soft edge; black outside
    vec2 e = (0.5 - abs(uv - 0.5)) * size;
    float r = curvature * 0.05 * size.y;
    vec2 k = r - e;
    float outside = length(max(k, 0.0)) + min(max(k.x, k.y), 0.0) - r;
    float edge = clamp(0.5 - outside, 0.0, 1.0);
    if (edge <= 0.0) {
        return vec3(0.0);
    }

    // the beams: the two game lines nearest, each a Gaussian across its line, wider where it is brighter (per
    // channel, as a real beam blooms), over the colour along the line
    float lines = CRT_GRID.y;
    float du = CRT_B.z / CRT_GRID.x;
    float dv = crt_tex_size().y > lines * 1.5 ? 0.25 / lines : 0.0;
    float y = uv.y * lines - 0.5;
    float yi = floor(y);
    float f = y - yi;
    vec3 c0 = crt_line(uv.x, (yi + 0.5) / lines, du, dv);
    vec3 c1 = crt_line(uv.x, (yi + 1.5) / lines, du, dv);
    vec3 plain = mix(c0, c1, f);
    vec3 s0 = mix(vec3(0.20), vec3(0.42), sqrt(c0));
    vec3 s1 = mix(vec3(0.20), vec3(0.42), sqrt(c1));
    vec3 beams = c0 * exp(-0.5 * f * f / (s0 * s0)) + c1 * exp(-0.5 * (1.0 - f) * (1.0 - f) / (s1 * s1));
    // (the gaps take light away: a mid-grey beam lights 1 / 1.25 of its line). Fewer than ~3 pixels a line cannot
    // draw a beam and its gap without moire: the lines fade out there
    float scan = CRT_A.x * smoothstep(1.8, 3.2, size.y / lines);
    vec3 col = mix(plain, beams * 1.25, scan);

    // glow: the picture blurred over a game line and a half around, added (bright parts bleed into the gaps)
    if (CRT_A.w > 0.0) {
        vec2 d = vec2(size.y / size.x, 1.0) * (1.5 / lines);
        vec2 g = d * 1.4142;
        vec3 sum = crt_tex(uv + vec2(d.x, 0.0)) + crt_tex(uv - vec2(d.x, 0.0)) + crt_tex(uv + vec2(0.0, d.y)) +
                   crt_tex(uv - vec2(0.0, d.y)) + crt_tex(uv + g) + crt_tex(uv - g) + crt_tex(uv + vec2(g.x, -g.y)) +
                   crt_tex(uv + vec2(-g.x, g.y));
        col += crt_lin(sum * 0.125) * CRT_A.w * 0.6;
    }

    // the phosphor mask, in window pixels: red, green and blue stripes (aperture grille), the stripes cut into
    // staggered slots (slot mask), or rows of them offset by half a triad (shadow mask). The lit stripe keeps its
    // colour, the other two dim; the mean is given back so the picture keeps its brightness
    if (CRT_A.y > 0.0) {
        float lo = 1.0 - CRT_A.y;
        vec2 p = floor(px / CRT_B.w);
        int kind = int(CRT_B.x + 0.5);
        float stripe;
        float gap = 1.0;
        if (kind == 2) {
            stripe = floor(mod(p.x + mod(p.y, 2.0) * 3.0, 6.0) * 0.5);
        } else {
            stripe = mod(p.x, 3.0);
            if (kind == 1 && mod(p.y + mod(floor(p.x / 3.0), 2.0) * 2.0, 4.0) < 1.0) {
                gap = lo;
            }
        }
        vec3 m = mix(vec3(lo), vec3(1.0), vec3(equal(vec3(stripe), vec3(0.0, 1.0, 2.0)))) * gap;
        col *= m * (3.0 / (1.0 + 2.0 * lo));
    }

    // dark edges: the tube's corners
    if (CRT_B.y > 0.0) {
        float t = clamp(uv.x * uv.y * (1.0 - uv.x) * (1.0 - uv.y) * 16.0, 0.0, 1.0);
        col *= mix(1.0, pow(t, 0.35), CRT_B.y);
    }
    return crt_disp(col) * edge;
}
