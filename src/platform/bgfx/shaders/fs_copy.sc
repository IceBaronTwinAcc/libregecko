$input v_uv, v_screen

#include "common.sh"

void main()
{
    vec2 uv = u_effect.z > 0.5 ? framebuffer_uv(v_uv) : v_uv;
    vec4 color = texture2DLod(s_frame, uv, 0.0);
    if (u_material[0].w > 0.5)
    {
        vec2 p = v_screen + vec2(u_material[0].z, 0.0);
        color = p.x < 0.0 || p.x >= u_material[0].x || p.y >= u_material[0].y
            ? vec4_splat(0.0) : texture2DLod(s_frame, framebuffer_uv(p / u_material[0].xy), 0.0);
    }
    if (u_effect.x != 256.0)
    {
        vec3 value = floor(rgb5(color) * u_effect.x / 256.0);
        color = vec4(expand5(value), any(greaterThan(value, vec3_splat(0.0))) ? 1.0 : 0.0);
    }
    if (u_effect.y > 0.0)
    {
        vec2 p = v_screen + vec2(u_material[1].z, 0.0);
        vec4 previous = p.x < 0.0 || p.x >= u_material[1].x || p.y >= u_material[1].y
            ? vec4_splat(0.0) : texture2DLod(s_second, framebuffer_uv(p / u_material[1].xy), 0.0);
        vec3 overlay = rgb5(previous);
        overlay = floor(overlay * u_effect.w / 256.0);
        vec3 value = floor((rgb5(color) * (256.0 - u_effect.y) + overlay * u_effect.y) / 256.0);
        float occupied = any(greaterThan(value, vec3_splat(0.0))) ||
            (same_rgb(rgb5(color), overlay) && color.a > 0.5 && previous.a > 0.5) ? 1.0 : 0.0;
        color = vec4(expand5(value), occupied);
    }
    if (u_backdrop.w > 0.5 && color.a < 0.5)
    {
        vec2 p = v_screen - vec2((u_frame.x - 320.0) * 0.5, 0.0);
        vec3 backdrop = rgb_bytes(texture2DLod(s_backdrop, p / vec2(320.0, 240.0), 0.0));
        color = vec4(floor(backdrop * u_backdrop.rgb / 256.0) / 255.0, 1.0);
    }
    gl_FragColor = color;
}
