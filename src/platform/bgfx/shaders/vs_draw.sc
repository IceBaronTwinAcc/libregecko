$input a_position, a_texcoord0, a_texcoord1, a_color0, a_texcoord2
$output v_uv, v_screen, v_material, v_color, v_bounds

#include "common.sh"

void main()
{
    gl_Position = vec4(a_position.x * 2.0 / u_frame.x - 1.0,
                       1.0 - a_position.y * 2.0 / u_frame.y, 0.0, 1.0);
    v_uv = a_texcoord0;
    v_screen = a_position;
    v_material = a_texcoord1;
    v_color = a_color0;
    v_bounds = a_texcoord2;
}
