$input v_uv, v_screen

#include "common.sh"
#include "xbrz.sh"

// Copyright (C) 2024 guest(r), GPLv2 or later. Matches LibreGecko's two-pass bilateral filter.
vec3 bilateral(vec2 p, vec2 axis)
{
    vec3 center = sample_frame(p);
    vec3 sum_color = center * 0.25;
    float sum_weight = 0.25;
    for (int tap = -2; tap <= 2; ++tap)
    {
        if (tap == 0)
            continue;
        vec3 sample_color = sample_frame(p + axis * float(tap));
        float difference = dot(abs(center - sample_color), vec3_splat(1.0));
        float brightness = dot(center + sample_color, vec3_splat(1.0)) + 255.0;
        float weight = clamp(0.35 - 2.33 * difference / brightness, 0.0, 0.25);
        weight *= abs(float(tap)) == 2.0 ? 0.18448740 : 0.53590624;
        sum_color += sample_color * weight;
        sum_weight += weight;
    }
    return floor(sum_color / sum_weight + 0.5);
}

void main()
{
    vec2 p = floor(v_screen);
    vec3 color;
    if (u_effect.x < 2.5)
        color = bilateral(p, u_effect.x < 1.5 ? vec2(1.0, 0.0) : vec2(0.0, 1.0));
    else
    {
        vec2 subpixel = mod(p, vec2_splat(2.0));
        p = floor(p / 2.0);
        if (u_effect.x > 3.5)
            color = xbrz_pixel(p, subpixel);
        else
        {
            vec2 bpos = p + vec2(0.0, -1.0), dpos = p + vec2(-1.0, 0.0);
            vec2 fpos = p + vec2(1.0, 0.0), hpos = p + vec2(0.0, 1.0);
            vec3 b = rgb_bytes(texture2DLod(s_second, framebuffer_uv((clamp(bpos, vec2_splat(0.0), u_effect.yz - 1.0) + 0.5) / u_effect.yz), 0.0));
            vec3 d = rgb_bytes(texture2DLod(s_second, framebuffer_uv((clamp(dpos, vec2_splat(0.0), u_effect.yz - 1.0) + 0.5) / u_effect.yz), 0.0));
            vec3 f = rgb_bytes(texture2DLod(s_second, framebuffer_uv((clamp(fpos, vec2_splat(0.0), u_effect.yz - 1.0) + 0.5) / u_effect.yz), 0.0));
            vec3 h = rgb_bytes(texture2DLod(s_second, framebuffer_uv((clamp(hpos, vec2_splat(0.0), u_effect.yz - 1.0) + 0.5) / u_effect.yz), 0.0));
            bool corner = !same_rgb(b, h) && !same_rgb(d, f);
            bool left = subpixel.x < 0.5;
            vec3 horizontal = left ? d : f;
            vec3 vertical = subpixel.y < 0.5 ? b : h;
            vec2 chosen = corner && same_rgb(horizontal, vertical) ? (left ? dpos : fpos) : p;
            color = sample_frame(chosen);
        }
    }
    gl_FragColor = vec4(color / 255.0, 1.0);
}
