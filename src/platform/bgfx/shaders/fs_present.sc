$input v_uv, v_screen

#include "common.sh"

void main()
{
    if (u_effect.w > 1.5)
    {
        gl_FragColor = u_color;
        return;
    }
    if (u_effect.x < 1.5)
    {
        vec4 color = texture2D(s_frame, u_effect.w > 0.5 ? v_uv : framebuffer_uv(v_uv));
        gl_FragColor = vec4(color.rgb, u_effect.w > 0.5 ? color.a : 1.0);
        return;
    }
    vec2 scale = u_effect.yz;
    vec2 p = v_uv * u_material[0].xy * scale - 0.5;
    vec2 base = floor(p);
    vec2 fraction = fract(p);
    vec2 lo = (floor(base / scale) + 0.5) / u_material[0].xy;
    vec2 hi = (floor((base + 1.0) / scale) + 0.5) / u_material[0].xy;
    vec3 a = texture2D(s_frame, framebuffer_uv(lo)).rgb;
    vec3 b = texture2D(s_frame, framebuffer_uv(vec2(hi.x, lo.y))).rgb;
    vec3 c = texture2D(s_frame, framebuffer_uv(vec2(lo.x, hi.y))).rgb;
    vec3 d = texture2D(s_frame, framebuffer_uv(hi)).rgb;
    gl_FragColor = vec4(mix(mix(a, b, fraction.x), mix(c, d, fraction.x), fraction.y), 1.0);
}
