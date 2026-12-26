$input v_texcoord0, v_spriteTint, v_spriteLayers

// fs_sprite_instanced with each instance's textures as layers of the sprites' arrays (vs_sprite_instanced_array):
// the same texels, filtered the same way inside a layer

#include <bgfx_shader.sh>

SAMPLER2DARRAY(s_diffuse, 0);
SAMPLER2DARRAY(s_alpha, 1); // the texture's "<name>a.raw" alpha, when u_spriteAlpha.x is 1
// x: 1 when s_diffuse is a texture of colours with its alpha in s_alpha, 0 when it is a single channel of alpha that is
// also the sprite's brightness; y: 1 for an added sprite (its colour is added times its alpha), 0 for one blended
// premultiplied; z: when above 0, a solid sprite drawn only where its alpha reaches z, in its colours times the tint
uniform vec4 u_spriteAlpha;

void main()
{
	// (the layers, whole numbers the same at every vertex)
	float diffuseLayer = floor(v_spriteLayers.x + 0.5);
	float alphaLayer = floor(v_spriteLayers.y + 0.5);
	vec4 texel = texture2DArray(s_diffuse, vec3(v_texcoord0.xy, diffuseLayer));
	if (u_spriteAlpha.z > 0.0)
	{
		float solidAlpha = texture2DArray(s_alpha, vec3(v_texcoord0.xy, alphaLayer)).r * v_spriteTint.a;
		if (solidAlpha < u_spriteAlpha.z)
		{
			discard;
		}
		gl_FragColor = vec4(texel.rgb * v_spriteTint.rgb, solidAlpha);
		return;
	}
	if (u_spriteAlpha.x > 0.5)
	{
		float alpha = texture2DArray(s_alpha, vec3(v_texcoord0.xy, alphaLayer)).r;
		texel = u_spriteAlpha.y > 0.5 ? vec4(texel.rgb, alpha) : vec4(texel.rgb * alpha, alpha);
	}
	else
	{
		texel = texel.rrrr;
	}
	gl_FragColor = texel * v_spriteTint;
}
