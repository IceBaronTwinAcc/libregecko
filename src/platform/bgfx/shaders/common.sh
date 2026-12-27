#include <bgfx_shader.sh>

SAMPLER2D(s_frame, 0);
SAMPLER2D(s_second, 1);
SAMPLER2D(s_vram, 2);
SAMPLER2D(s_backdrop, 3);
SAMPLER2D(s_mask, 4);
uniform vec4 u_frame;
uniform vec4 u_effect;
uniform vec4 u_color;
uniform vec4 u_material[2];
uniform vec4 u_backdrop;

vec2 framebuffer_uv(vec2 uv)
{
    return vec2(uv.x, u_frame.z > 0.5 ? 1.0 - uv.y : uv.y);
}

vec3 rgb_bytes(vec4 color)
{
    return floor(color.rgb * 255.0 + 0.5);
}

vec3 rgb5(vec4 color)
{
    return floor(rgb_bytes(color) / 8.0);
}

vec3 expand5(vec3 color)
{
    return (color * 8.0 + floor(color / 4.0)) / 255.0;
}

vec3 sample_frame(vec2 p)
{
    p = clamp(p, vec2(0.0, 0.0), u_effect.yz - vec2(1.0, 1.0));
    return rgb_bytes(texture2DLod(s_frame, framebuffer_uv((p + 0.5) / u_effect.yz), 0.0));
}

bool same_rgb(vec3 a, vec3 b)
{
    return all(equal(a, b));
}
