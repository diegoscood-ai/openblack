$input v_texcoord0, v_color0

#include <bgfx_shader.sh>

SAMPLER2D(s_diffuse, 0);
// x: the alpha a texel is drawn from (a cut-out: drawn whole or not at all, so the plants need no sorting)
uniform vec4 u_plantCutout;

// A plant's sprite: its texel shaded by the plant's shade (darker by up to a fifth), hazed as an object is (its colour
// times the factor, the haze colour added)
void main()
{
	vec4 texel = texture2D(s_diffuse, v_texcoord0.xy);
	if (texel.a < u_plantCutout.x)
	{
		discard;
	}
	float shade = 1.0f - 0.2f * v_texcoord0.z;
	vec3 colour = floor(texel.rgb * shade * 255.0f + 0.5f);
	colour = v_color0.a < 1.0f ? floor(colour * v_color0.a) : colour;
	gl_FragColor = vec4(min(colour + v_color0.rgb * 255.0f, vec3_splat(255.0f)) / 255.0f, 1.0f);
}
