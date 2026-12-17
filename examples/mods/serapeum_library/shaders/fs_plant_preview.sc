$input v_texcoord0, v_color0

#include <bgfx_shader.sh>

// The Mods tab's preview of a plant kind (vs_plant_preview.sc): its sprite, cut out at half alpha, in its colour
SAMPLER2D(s_diffuse, 0);

void main()
{
	vec4 texel = texture2D(s_diffuse, v_texcoord0.xy);
	if (texel.a < 0.5f)
	{
		discard;
	}
	gl_FragColor = vec4(texel.rgb * v_color0.rgb, 1.0f);
}
