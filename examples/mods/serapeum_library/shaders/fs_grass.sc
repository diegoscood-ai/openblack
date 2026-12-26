$input v_texcoord0, v_color0, v_landSpecular

#include <bgfx_shader.sh>

// The mods' grass's tufts (vs_grass.sc): the picture's texel, a cut-out, drawn as fs_object.sc draws a lit
// model's texel, its colour times the light plus the specular
SAMPLER2DARRAY(s_diffuse, 0);

// The alpha a picture's texel is drawn from (a cut-out; graphics::plant_layers::k_Cutout)
#define k_AlphaCut 0.5f

void main()
{
	// at the mip level the tuft's own height on the screen chose (vs_grass.sc), so each level's kept coverage holds
	vec4 texel = texture2DArrayLod(s_diffuse, vec3(v_texcoord0.xy, v_texcoord0.z), v_texcoord0.w);
	if (texel.a < k_AlphaCut)
	{
		discard;
	}
	gl_FragColor = vec4(texel.rgb * v_color0.rgb + v_landSpecular, 1.0f);
}
