$input a_position, a_texcoord0, a_normal, i_data0, i_data1, i_data2, i_data3, i_data4
$output v_texcoord0, v_color0, v_mistSpecular

#include <bgfx_shader.sh>

// vs_cloud's mist, one instance of a run of them drawn at once (Renderer::FlushMists), with vs_cloud's maths in
// vs_cloud's order. The model matrix is rebuilt from the mists' shared turn (u_mistRight, u_mistAxis, u_mistUp: the
// columns of billboard::MistBasis) scaled by the instance's sizes (i_data0.w along local x, i_data1.w along local y
// and z) and moved to its position (i_data0.xyz), the same cells as the draw's own matrix. The instance also carries
// what vs_cloud reads from its uniforms: the light in the mesh's space (i_data1.xyz, u_cloudLight), the atlas offset
// and the ambient (i_data2.xyz, u_cloud), the colour (i_data3, u_cloudColour) and the specular (i_data2.w, i_data4.xy,
// u_cloudSpecular, to the fragment shader unchanged)
#include "model_light.sh"

uniform vec4 u_mistRight;
uniform vec4 u_mistAxis;
uniform vec4 u_mistUp;

void main()
{
	mat4 model = mtxFromCols(vec4(u_mistRight.xyz * i_data0.w, 0.0f), vec4(u_mistAxis.xyz * i_data1.w, 0.0f),
	                         vec4(u_mistUp.xyz * i_data1.w, 0.0f), vec4(i_data0.xyz, 1.0f));
	v_texcoord0 = vec4(a_texcoord0 + i_data2.xy, 0.0f, 0.0f);
	float ambient = floor(i_data2.z * 256.0f + 0.5f);
	float factor = ModelLightFactor(ModelLightI(a_normal.xyz, i_data1.xyz, false), ambient);
	vec3 colour = floor(i_data3.rgb * 255.0f + 0.5f);
	v_color0 = vec4(ModelLightDiffuse(colour, factor) / 255.0f, i_data3.a);
	gl_Position = mul(u_viewProj, mul(model, vec4(a_position.xyz, 1.0f)));
	v_mistSpecular = vec4(i_data2.w, i_data4.xy, 0.0f);
}
