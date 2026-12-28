$input v_texcoord0, v_color0, v_mistSpecular

#include <bgfx_shader.sh>

SAMPLER2D(s_diffuse, 0); // Data\Textures\smoke.raw
SAMPLER2D(s_alpha, 1);   // smokea.raw

// fs_cloud with each instance's specular (vs_mist_instanced) in place of u_cloudSpecular
void main()
{
	vec4 texel = vec4(texture2DLod(s_diffuse, v_texcoord0.xy, 0.0f).rgb, texture2DLod(s_alpha, v_texcoord0.xy, 0.0f).r);
	gl_FragColor = vec4(texel.rgb * v_color0.rgb + v_mistSpecular.rgb, texel.a * v_color0.a);
}
