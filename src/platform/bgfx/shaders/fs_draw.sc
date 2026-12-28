$input v_uv, v_screen, v_material, v_color, v_bounds

#include "common.sh"

float word_at(vec2 p)
{
    p = mod(p, vec2(1024.0, 512.0));
    vec2 bytes = floor(texture2DLod(s_vram, (p + 0.5) / vec2(1024.0, 512.0), 0.0).rg * 255.0 + 0.5);
    return bytes.x + bytes.y * 256.0;
}

void main()
{
    vec4 material = floor(v_material + 0.5);
    vec4 draw_color = floor(v_color * 255.0 + 0.5);
    vec4 draw_page = vec4(mod(material.x, 16.0) * 64.0, mod(floor(material.x / 16.0), 2.0) * 256.0,
                          mod(floor(material.x / 128.0), 4.0), material.y * 16.0);
    vec4 draw_primitive = vec4(material.z > 0.5 ? 1.0 : 0.0, draw_color.a > 0.5 ? 1.0 : 0.0,
                               material.z, material.w);
    vec4 bounds = floor(v_bounds + 0.5);
    float word = 0.0;
    vec3 color = floor(draw_color.rgb / 8.0);
    float stp = 0.0;
    bool textured = draw_primitive.x > 0.5;
    if (textured)
    {
        vec2 uv;
        if (draw_primitive.z > 2.5)
            uv = clamp(floor(v_uv + 0.00001), bounds.xy, bounds.zw);
        else
            uv = floor(v_uv - (dFdx(v_uv) - dFdy(v_uv)) * 0.5 + 0.00001);
        float depth = draw_page.z;
        float divisor = depth < 0.5 ? 4.0 : (depth < 1.5 ? 2.0 : 1.0);
        word = word_at(draw_page.xy + vec2(floor(uv.x / divisor), uv.y));
        if (depth < 1.5)
        {
            float shift = mod(uv.x, divisor) * (depth < 0.5 ? 4.0 : 8.0);
            float index = mod(floor(word / exp2(shift)), depth < 0.5 ? 16.0 : 256.0);
            float address = draw_page.w + index;
            word = word_at(vec2(mod(address, 1024.0), floor(address / 1024.0)));
        }
        stp = floor(word / 32768.0);
        color = vec3(mod(word, 32.0), mod(floor(word / 32.0), 32.0), mod(floor(word / 1024.0), 32.0));
        bool modulate = depth < 1.5 ||
            (draw_primitive.z < 1.5 && draw_primitive.y < 0.5 && all(notEqual(draw_color.rgb, vec3_splat(128.0))));
        if (modulate)
            color = min(vec3_splat(31.0), floor(color * floor(draw_color.rgb / 8.0) / 16.0));
        if (word == 0.0 || (depth < 1.5 && stp == 0.0 && all(equal(color, vec3_splat(0.0)))))
            discard;
    }
    bool blended = false;
    if (draw_primitive.w < 255.0)
    {
        vec3 previous = rgb5(texture2DLod(s_second, framebuffer_uv(v_screen / u_frame.xy), 0.0));
        color = floor((color * draw_primitive.w + previous * (255.0 - draw_primitive.w) + 127.0) / 255.0);
        blended = true;
    }
    else if (draw_primitive.y > 0.5 && (!textured || stp > 0.5))
    {
        vec3 previous = rgb5(texture2DLod(s_second, framebuffer_uv(v_screen / u_frame.xy), 0.0));
        color = floor(color / 2.0) + floor(previous / 2.0);
        blended = true;
    }
    float occupied = any(greaterThan(color, vec3_splat(0.0))) || (stp > 0.5 && !blended) ? 1.0 : 0.0;
    gl_FragColor = vec4(expand5(color), occupied);
}
