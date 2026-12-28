$input v_texcoord0, v_color0, v_landSpecular

#include <bgfx_shader.sh>

// The mods' grass's tufts (vs_grass.sc): the picture's texel, a cut-out, drawn as fs_object.sc draws a lit
// model's texel, its colour times the light plus the specular
SAMPLER2DARRAY(s_diffuse, 0);
// each liked row's own pictures' array (mod_grass::ArrayNameOf), so a row's pictures never change another's
SAMPLER2DARRAY(s_grassRow1, 8);
SAMPLER2DARRAY(s_grassRow2, 9);
SAMPLER2DARRAY(s_grassRow3, 10);

// The alpha a picture's texel is drawn from (a cut-out; graphics::plant_layers::k_Cutout)
#define k_AlphaCut 0.5f

void main()
{
	// at the mip level the tuft's own height on the screen chose (vs_grass.sc), so each level's kept coverage holds
	// the row's array by the layer's steps of 64 (vs_grass.sc; the rows of one picture size share one), the catch-all's first
	float row = floor((v_texcoord0.z + 0.5f) / 64.0f);
	float layer = v_texcoord0.z - (64.0f * row);
	vec4 texel;
	if (row < 0.5f)
	{
		texel = texture2DArrayLod(s_diffuse, vec3(v_texcoord0.xy, layer), v_texcoord0.w);
	}
	else if (row < 1.5f)
	{
		texel = texture2DArrayLod(s_grassRow1, vec3(v_texcoord0.xy, layer), v_texcoord0.w);
	}
	else if (row < 2.5f)
	{
		texel = texture2DArrayLod(s_grassRow2, vec3(v_texcoord0.xy, layer), v_texcoord0.w);
	}
	else
	{
		texel = texture2DArrayLod(s_grassRow3, vec3(v_texcoord0.xy, layer), v_texcoord0.w);
	}
	if (texel.a < k_AlphaCut)
	{
		discard;
	}
	gl_FragColor = vec4(texel.rgb * v_color0.rgb + v_landSpecular, 1.0f);
}
