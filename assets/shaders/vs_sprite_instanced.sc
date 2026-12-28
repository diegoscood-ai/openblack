$input a_position, i_data0, i_data1, i_data2, i_data3, i_data4
$output v_texcoord0, v_spriteTint

// vs_sprite's sprite, one instance of a run of them drawn at once (Renderer::FlushSprites): the instance's model matrix
// (i_data0..2: its first three columns' xyz, and its fourth column's x, y and z in their w; its last row 0 0 0 1),
// its sample rectangle (i_data3) and its tint (i_data4, to the fragment shader unchanged), with vs_sprite's maths in
// vs_sprite's order

#define BGFX_CONFIG_MAX_BONES 1
#include <bgfx_shader.sh>

void main()
{
	mat4 model = mtxFromCols(vec4(i_data0.xyz, 0.0f), vec4(i_data1.xyz, 0.0f), vec4(i_data2.xyz, 0.0f),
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
}
