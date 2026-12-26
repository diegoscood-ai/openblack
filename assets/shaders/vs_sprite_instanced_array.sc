$input a_position, i_data0, i_data1, i_data2, i_data3, i_data4
$output v_texcoord0, v_spriteTint, v_spriteLayers

// vs_sprite_instanced's sprite with its textures as layers of the sprites' texture arrays (Renderer::FlushSprites): the
// same matrix, sample rectangle and tint, but the model's third column is not read. The sprite plane has no z (its
// vertices are 2D, Primitive::CreatePlane, asserted where the runs are drawn), so that column only ever multiplies 0;
// its xyz carry the diffuse's and the alpha's layers instead (i_data2.x, i_data2.y), and the sums are the same

#define BGFX_CONFIG_MAX_BONES 1
#include <bgfx_shader.sh>

void main()
{
	mat4 model = mtxFromCols(vec4(i_data0.xyz, 0.0f), vec4(i_data1.xyz, 0.0f), vec4(0.0f, 0.0f, 0.0f, 0.0f),
	                         vec4(i_data0.w, i_data1.w, i_data2.w, 1.0f));
	v_texcoord0.xy = vec2(a_position.x * 0.5f + 0.5f, 0.5f - a_position.y * 0.5f);
	v_texcoord0.xy = v_texcoord0.xy * i_data3.xy + i_data3.zw;

	vec3 translation = mul(model, vec4(0.0f, 0.0f, 0.0f, 1.0f)).xyz;
	vec4 position = a_position;
	position.xyz = mul(model, vec4(position.xyz, 0.0)).xyz;
	position.xyz = mul(u_invView, vec4(position.xyz, 0.0)).xyz;
	position.xyz += translation;
	gl_Position = mul(u_viewProj, position);
	v_spriteTint = i_data4;
	v_spriteLayers = i_data2.xy;
}
