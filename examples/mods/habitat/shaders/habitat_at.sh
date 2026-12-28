// The land's habitat map, the one way the mods' shaders read it (docs/wiki/sdk/habitat.md#for-shaders): the habitat
// mod's own include, which a plant mod's vertex shader includes (it requires the habitat). One texel each 5 m of the
// land, x-major: a world point (x, z) reads at (z, x) times one over the map's side in metres (HabitatUv). Each read
// gives the texel's bytes as 0 to 1; the comments say how each channel turns into metres, shares and degrees.
#ifndef HABITAT_AT_SH
#define HABITAT_AT_SH

// the ground: R the metres to the nearest building's footprint or field (x 255 x 0.25), G the sand's share, B the
// fertility, A the slope (x 255 x 0.5 degrees)
SAMPLER2D(s_habitat, 5);
// the water: R the metres to fresh water, G to the sea (each x 255 x 0.25)
SAMPLER2D(s_habitatWater, 6);
// the masks: R the metres to the nearest path's edge (x 255 x 0.25), G its strength, B the land's painted vegetation
// (its .habitat's NOVG; all where unpainted), A the metres to the nearest sparse print (x 255 x 0.25; 255 none)
SAMPLER2D(s_habitatPaths, 7);

// The map's coordinates of a world point (x, z), given one over the map's side in metres
vec2 HabitatUv(vec2 worldXZ, float inverseSide)
{
	return worldXZ.yx * inverseSide;
}
vec4 HabitatGround(vec2 uv)
{
	return texture2DLod(s_habitat, uv, 0.0f);
}
vec4 HabitatWater(vec2 uv)
{
	return texture2DLod(s_habitatWater, uv, 0.0f);
}
vec4 HabitatPaths(vec2 uv)
{
	return texture2DLod(s_habitatPaths, uv, 0.0f);
}

#endif // HABITAT_AT_SH
