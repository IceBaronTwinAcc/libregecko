$input v_uv, v_screen

#include "common.sh"
#include "xbrz.sh"

void main()
{
    vec2 p = floor(v_screen);
    gl_FragColor = vec4(corner_mask(p).x, corner_mask(p - vec2(1.0, 0.0)).y,
                        corner_mask(p - vec2(0.0, 1.0)).z, corner_mask(p - vec2(1.0, 1.0)).w) / 255.0;
}
