$input v_uv, v_screen

#include "common.sh"

float word_at(vec2 p)
{
    p = mod(p, vec2(1024.0, 512.0));
    vec2 bytes = floor(texture2DLod(s_vram, (p + 0.5) / vec2(1024.0, 512.0), 0.0).rg * 255.0 + 0.5);
    return bytes.x + bytes.y * 256.0;
}

void main()
{
    float word = 0.0;
    vec3 color = floor(u_color.rgb / 8.0);
    float stp = 0.0;
    bool textured = u_material[1].x > 0.5;
    if (textured)
    {
        vec2 uv;
        if (u_material[1].z > 2.5)
            uv = clamp(floor(v_uv + 0.00001), u_effect.xy, u_effect.zw);
        else
            uv = floor(v_uv - (dFdx(v_uv) - dFdy(v_uv)) * 0.5 + 0.00001);
        float depth = u_material[0].z;
        float divisor = depth < 0.5 ? 4.0 : (depth < 1.5 ? 2.0 : 1.0);
        word = word_at(u_material[0].xy + vec2(floor(uv.x / divisor), uv.y));
        if (depth < 1.5)
        {
            float shift = mod(uv.x, divisor) * (depth < 0.5 ? 4.0 : 8.0);
            float index = mod(floor(word / exp2(shift)), depth < 0.5 ? 16.0 : 256.0);
            float address = u_material[0].w + index;
            word = word_at(vec2(mod(address, 1024.0), floor(address / 1024.0)));
        }
        stp = floor(word / 32768.0);
        color = vec3(mod(word, 32.0), mod(floor(word / 32.0), 32.0), mod(floor(word / 1024.0), 32.0));
        bool modulate = depth < 1.5 ||
            (u_material[1].z < 1.5 && u_material[1].y < 0.5 && all(notEqual(u_color.rgb, vec3_splat(128.0))));
        if (modulate)
            color = min(vec3_splat(31.0), floor(color * floor(u_color.rgb / 8.0) / 16.0));
        if (word == 0.0 || (depth < 1.5 && stp == 0.0 && all(equal(color, vec3_splat(0.0)))))
            discard;
    }
    bool blended = false;
    if (u_material[1].w < 255.0)
    {
        vec3 previous = rgb5(texture2DLod(s_second, framebuffer_uv(v_screen / u_frame.xy), 0.0));
        color = floor((color * u_material[1].w + previous * (255.0 - u_material[1].w) + 127.0) / 255.0);
        blended = true;
    }
    else if (u_material[1].y > 0.5 && (!textured || stp > 0.5))
    {
        vec3 previous = rgb5(texture2DLod(s_second, framebuffer_uv(v_screen / u_frame.xy), 0.0));
        color = floor(color / 2.0) + floor(previous / 2.0);
        blended = true;
    }
    float occupied = any(greaterThan(color, vec3_splat(0.0))) || (stp > 0.5 && !blended) ? 1.0 : 0.0;
    gl_FragColor = vec4(expand5(color), occupied);
}
