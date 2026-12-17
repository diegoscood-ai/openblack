$input v_texcoord0, v_texcoord1, v_color0, v_landLight, v_landSpecular

#include <bgfx_shader.sh>

SAMPLER2D(s_diffuse, 0);
// a tinted kind's tint picture (mod_plants::TintOf): r the sprite's luminance, g the share of it in the ground's colour
SAMPLER2D(s_tint, 1);
// x: the alpha a texel is drawn from (a cut-out: drawn whole or not at all, so the plants need no sorting); y: 1 for a
// kind tinted by the ground; z: its tint picture's gain; w: its saturation (1 its own colours, 0 grey)
uniform vec4 u_plantCutout;
// z: 1 for a kind in the shallows (vs_plant.sc): its colour drawn with the coast alpha it carries (v_texcoord0.w),
// SRCALPHA / INVSRCALPHA over the sea, as the land over it
uniform vec4 u_plantShape;
// x: how far a plant's colour is pulled towards its ground's at its foot (0 by day, more at night: user, 2026-12-15,
// the grass's own bright yellow tips stood out of the dark land)
uniform vec4 u_plantNight;

// A plant's sprite: its texel, a tinted kind's leaves its luminance times the land's colour at its foot, in the land's
// light there, shaded by the plant's shade (darker by up to a fifth), with the land's specular added and hazed as an
// object is (its colour times the factor; the specular and the haze colour added, saturated)
void main()
{
	vec4 texel = texture2D(s_diffuse, v_texcoord0.xy);
	if (texel.a < u_plantCutout.x)
	{
		discard;
	}
	vec3 own = texel.rgb;
	if (u_plantCutout.y > 0.5f && v_texcoord1.a > 0.5f)
	{
		vec4 tint = texture2D(s_tint, v_texcoord0.xy);
		own = mix(own, min(tint.r * u_plantCutout.z * v_texcoord1.rgb, vec3_splat(1.0f)), tint.g);
	}
	// its saturation, about its luminance
	own = clamp(mix(vec3_splat(dot(own, vec3(0.2126f, 0.7152f, 0.0722f))), own, u_plantCutout.w), 0.0f, 1.0f);
	// at night towards its ground's colour, where the land has one under it
	if (v_texcoord1.a > 0.5f)
	{
		own = mix(own, v_texcoord1.rgb, u_plantNight.x);
	}
	float shade = 1.0f - 0.2f * v_texcoord0.z;
	vec3 colour = floor(min(own * v_landLight, vec3_splat(1.0f)) * shade * 255.0f + 0.5f);
	colour = v_color0.a < 1.0f ? floor(colour * v_color0.a) : colour;
	vec3 specular = floor(v_landSpecular * 255.0f + 0.5f) + v_color0.rgb * 255.0f;
	gl_FragColor = vec4(min(colour + specular, vec3_splat(255.0f)) / 255.0f, u_plantShape.z > 0.5f ? v_texcoord0.w : 1.0f);
}
