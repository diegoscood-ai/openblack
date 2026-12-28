// The mods' grass's distance (docs/wiki/sdk/grass.md#distance), the GPU side of graphics::nature_distance
// (src/Graphics/NatureDistance.h): the same functions, in the same order of operations
#ifndef NATURE_DISTANCE_SH
#define NATURE_DISTANCE_SH

// the share of the draw distance from which things thin out; the share's span a thing grows in over
#define NATURE_FULL_SHARE 0.8
#define NATURE_GROW_BAND 0.08

float NatureSmoothStep(float from, float to, float x)
{
	if (!(to > from))
	{
		return x < from ? 0.0 : 1.0;
	}
	float t = clamp((x - from) / (to - from), 0.0, 1.0);
	return t * t * (3.0 - 2.0 * t);
}

// the share of things drawn `along` metres from the camera along the ground, for a draw distance
float NatureShare(float along, float drawDistance)
{
	return 1.0 - NatureSmoothStep(NATURE_FULL_SHARE * drawDistance, drawDistance, along);
}

// a thing's size factor for a share: 0 at or below its pick, 1 a grow band above it
float NatureDrawnScale(float pick, float share)
{
	return NatureSmoothStep(pick, pick + NATURE_GROW_BAND, share);
}

#endif // NATURE_DISTANCE_SH
