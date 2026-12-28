$input a_position, a_texcoord0
$output v_uv, v_screen

#include "common.sh"

void main()
{
    gl_Position = vec4(a_position.x * 2.0 / u_frame.x - 1.0,
                       1.0 - a_position.y * 2.0 / u_frame.y, 0.0, 1.0);
    v_uv = a_texcoord0;
    v_screen = a_position;
}
