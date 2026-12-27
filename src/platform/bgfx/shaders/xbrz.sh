// xBRZ 2x: GPLv2-or-later, adapted from DeSmuME / libretro xbrz-freescale via LibreGecko's integer implementation.
float distance_rgb(vec3 a, vec3 b)
{
    vec3 delta = a - b;
    float y = floor(dot(delta, vec3(67.0, 174.0, 15.0)) / 256.0);
    return abs(y) + abs(floor(136.0 * (delta.b - y) / 256.0)) +
        abs(floor(174.0 * (delta.r - y) / 256.0));
}

bool near_rgb(vec3 a, vec3 b)
{
    return distance_rgb(a, b) < 36.0;
}

vec4 corner_mask(vec2 p)
{
    vec3 E = sample_frame(p), F = sample_frame(p + vec2(1.0, 0.0));
    vec3 H = sample_frame(p + vec2(0.0, 1.0)), I = sample_frame(p + vec2(1.0, 1.0));
    if ((same_rgb(E, F) && same_rgb(H, I)) || (same_rgb(E, H) && same_rgb(F, I)))
        return vec4_splat(0.0);
    float hf = distance_rgb(sample_frame(p + vec2(-1.0, 1.0)), E) +
        distance_rgb(E, sample_frame(p + vec2(1.0, -1.0))) +
        distance_rgb(sample_frame(p + vec2(0.0, 2.0)), I) +
        distance_rgb(I, sample_frame(p + vec2(2.0, 0.0))) + 4.0 * distance_rgb(H, F);
    float ei = distance_rgb(sample_frame(p + vec2(-1.0, 0.0)), H) +
        distance_rgb(H, sample_frame(p + vec2(1.0, 2.0))) +
        distance_rgb(sample_frame(p + vec2(0.0, -1.0)), F) +
        distance_rgb(F, sample_frame(p + vec2(2.0, 1.0))) + 4.0 * distance_rgb(E, I);
    float mode = 18.0 * min(hf, ei) < 5.0 * max(hf, ei) ? 2.0 : 1.0;
    return vec4(hf < ei && !same_rgb(E, F) && !same_rgb(E, H) ? mode : 0.0,
                hf > ei && !same_rgb(F, E) && !same_rgb(F, I) ? mode : 0.0,
                hf > ei && !same_rgb(H, E) && !same_rgb(H, I) ? mode : 0.0,
                hf < ei && !same_rgb(I, F) && !same_rgb(I, H) ? mode : 0.0);
}

float corner_weight(float shape, vec2 subpixel)
{
    if (subpixel.x > 0.5 && subpixel.y > 0.5)
        return shape < 0.5 ? 53.0 : (shape < 1.5 ? 128.0 : (shape < 3.5 ? 187.0 : 216.0));
    if (subpixel.x < 0.5 && subpixel.y > 0.5)
        return shape == 2.0 ? 69.0 : (shape == 4.0 ? 40.0 : 0.0);
    if (subpixel.x > 0.5 && subpixel.y < 0.5)
        return shape == 3.0 ? 69.0 : (shape == 4.0 ? 40.0 : 0.0);
    return 0.0;
}

vec3 blend_corner(vec3 out_color, vec3 color, float shape, vec2 subpixel)
{
    float weight = corner_weight(shape, subpixel);
    return floor((out_color * (256.0 - weight) + color * weight + 128.0) / 256.0);
}

vec3 xbrz_pixel(vec2 p, vec2 subpixel)
{
    vec3 A = sample_frame(p + vec2(-1.0, -1.0)), B = sample_frame(p + vec2(0.0, -1.0));
    vec3 C = sample_frame(p + vec2(1.0, -1.0)), D = sample_frame(p + vec2(-1.0, 0.0));
    vec3 E = sample_frame(p), F = sample_frame(p + vec2(1.0, 0.0));
    vec3 G = sample_frame(p + vec2(-1.0, 1.0)), H = sample_frame(p + vec2(0.0, 1.0));
    vec3 I = sample_frame(p + vec2(1.0, 1.0));
    vec4 mask = floor(texture2DLod(s_mask, framebuffer_uv((p + 0.5) / u_effect.yz), 0.0) * 255.0 + 0.5);
    vec3 result = E;
    float shape;
    bool line_blend, shallow, steep;
    if (mask.x > 0.0)
    {
        line_blend = mask.x == 2.0 || !((mask.z > 0.0 && !near_rgb(E, G)) || (mask.y > 0.0 && !near_rgb(E, C)) ||
            (near_rgb(G, H) && near_rgb(H, I) && near_rgb(I, F) && near_rgb(F, C) && !near_rgb(E, I)));
        shallow = 11.0 * distance_rgb(F, G) <= 5.0 * distance_rgb(H, C) && !same_rgb(E, G) && !same_rgb(D, G);
        steep = 11.0 * distance_rgb(H, C) <= 5.0 * distance_rgb(F, G) && !same_rgb(E, C) && !same_rgb(B, C);
        shape = line_blend ? 1.0 + (shallow ? 1.0 : 0.0) + (steep ? 2.0 : 0.0) : 0.0;
        result = blend_corner(result, distance_rgb(E, F) <= distance_rgb(E, H) ? F : H, shape, subpixel);
    }
    if (mask.y > 0.0)
    {
        line_blend = mask.y == 2.0 || !((mask.x > 0.0 && !near_rgb(E, A)) || (mask.w > 0.0 && !near_rgb(E, I)) ||
            (near_rgb(A, D) && near_rgb(D, G) && near_rgb(G, H) && near_rgb(H, I) && !near_rgb(E, G)));
        shallow = 11.0 * distance_rgb(H, A) <= 5.0 * distance_rgb(D, I) && !same_rgb(E, A) && !same_rgb(B, A);
        steep = 11.0 * distance_rgb(D, I) <= 5.0 * distance_rgb(H, A) && !same_rgb(E, I) && !same_rgb(F, I);
        shape = line_blend ? 1.0 + (shallow ? 1.0 : 0.0) + (steep ? 2.0 : 0.0) : 0.0;
        result = blend_corner(result, distance_rgb(E, D) <= distance_rgb(E, H) ? D : H, shape,
                              vec2(subpixel.y, 1.0 - subpixel.x));
    }
    if (mask.z > 0.0)
    {
        line_blend = mask.z == 2.0 || !((mask.w > 0.0 && !near_rgb(E, I)) || (mask.x > 0.0 && !near_rgb(E, A)) ||
            (near_rgb(I, F) && near_rgb(F, C) && near_rgb(C, B) && near_rgb(B, A) && !near_rgb(E, C)));
        shallow = 11.0 * distance_rgb(B, I) <= 5.0 * distance_rgb(F, A) && !same_rgb(E, I) && !same_rgb(H, I);
        steep = 11.0 * distance_rgb(F, A) <= 5.0 * distance_rgb(B, I) && !same_rgb(E, A) && !same_rgb(D, A);
        shape = line_blend ? 1.0 + (shallow ? 1.0 : 0.0) + (steep ? 2.0 : 0.0) : 0.0;
        result = blend_corner(result, distance_rgb(E, B) <= distance_rgb(E, F) ? B : F, shape,
                              vec2(1.0 - subpixel.y, subpixel.x));
    }
    if (mask.w > 0.0)
    {
        line_blend = mask.w == 2.0 || !((mask.y > 0.0 && !near_rgb(E, C)) || (mask.z > 0.0 && !near_rgb(E, G)) ||
            (near_rgb(C, B) && near_rgb(B, A) && near_rgb(A, D) && near_rgb(D, G) && !near_rgb(E, A)));
        shallow = 11.0 * distance_rgb(D, C) <= 5.0 * distance_rgb(B, G) && !same_rgb(E, C) && !same_rgb(F, C);
        steep = 11.0 * distance_rgb(B, G) <= 5.0 * distance_rgb(D, C) && !same_rgb(E, G) && !same_rgb(H, G);
        shape = line_blend ? 1.0 + (shallow ? 1.0 : 0.0) + (steep ? 2.0 : 0.0) : 0.0;
        result = blend_corner(result, distance_rgb(E, B) <= distance_rgb(E, D) ? B : D, shape,
                              vec2(1.0 - subpixel.x, 1.0 - subpixel.y));
    }
    return result;
}
