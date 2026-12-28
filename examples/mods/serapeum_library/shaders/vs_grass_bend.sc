$input a_position, a_texcoord0, a_color0
$output v_texcoord0, v_color0

#include <bgfx_shader.sh>

// The grass's bend texture's pass (fs_grass_bend.sc, src/Graphics/GrassBend.h): one quad over the whole target, given in
// its clip space
void main()
{
	gl_Position = vec4(a_position.xy, 0.0, 1.0);
	v_texcoord0 = vec4(a_texcoord0, 0.0, 0.0);
	v_color0 = a_color0;
}
