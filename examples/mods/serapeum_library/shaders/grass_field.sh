// The mods' grass's field, the GPU side of graphics::grass_field (src/Graphics/GrassField.h), step for step: the
// field's hash, its patches, its tussocks, its sizes and its picture draw, for the tufts (vs_grass.sc)
#ifndef GRASS_FIELD_SH
#define GRASS_FIELD_SH

// Three numbers from 0 to 1 from a point (a field's square and a stream), the same on every machine to the float's
// precision: no sine, so no driver's own sine changes it
vec3 FieldHash(vec3 p)
{
	p = fract(p * vec3(0.1031f, 0.1030f, 0.0973f));
	p += dot(p, p.yxz + 33.33f);
	return fract((p.xxy + p.yxx) * p.zyx);
}

// The grid holds this many squares for each tuft kept (grass_field::k_FieldPeak), so the densest patches can hold it
#define k_FieldPeak 1.5f

// The grass's patches (grass_field::PatchAt): value noise of hashed lattice values, smoothly blended, of three sizes,
// each on a lattice turned its own way (so no lattice lines run along the land's cells), 0 to 1 and even about 0.5,
// fixed in the world
float PatchNoise(vec2 xz, float size, float stream, vec2 turn)
{
	vec2 at = vec2(turn.x * xz.x + turn.y * xz.y, -turn.y * xz.x + turn.x * xz.y) / size;
	vec2 cell = floor(at);
	vec2 f = at - cell;
	vec2 w = f * f * (3.0f - 2.0f * f);
	float a = FieldHash(vec3(cell, stream)).x;
	float b = FieldHash(vec3(cell + vec2(1.0f, 0.0f), stream)).x;
	float c = FieldHash(vec3(cell + vec2(0.0f, 1.0f), stream)).x;
	float d = FieldHash(vec3(cell + vec2(1.0f, 1.0f), stream)).x;
	return mix(mix(a, b, w.x), mix(c, d, w.x), w.y);
}
float PatchAt(vec2 xz)
{
	return 0.15f * PatchNoise(xz, 1.7f, 7.0f, vec2(0.9205048535f, 0.3907311285f)) +
	       0.45f * PatchNoise(xz, 6.1f, 8.0f, vec2(0.7986355100f, 0.6018150232f)) +
	       0.4f * PatchNoise(xz, 23.3f, 9.0f, vec2(0.4848096202f, 0.8746197071f));
}
// The clusters (grass_field::ClusterPull): a tuft drawn towards the nearest of the jittered centres of a lattice of
// 2.5 m cells (turned 29 degrees), by its own share of up to 0.8 of the way, so the tufts gather in tussocks
vec2 ClusterPull(vec2 xz, float pull)
{
	vec2 turn = vec2(0.8746197071f, 0.4848096202f);
	vec2 at = vec2(turn.x * xz.x + turn.y * xz.y, -turn.y * xz.x + turn.x * xz.y) / 2.5f;
	vec2 cell = floor(at);
	vec2 nearest = at;
	float best = 1.0e9f;
	for (int z = -1; z <= 1; ++z)
	{
		for (int x = -1; x <= 1; ++x)
		{
			vec2 other = cell + vec2(float(x), float(z));
			vec2 centre = other + FieldHash(vec3(other, 11.0f)).xy;
			vec2 offset = centre - at;
			float distance = dot(offset, offset);
			if (distance < best)
			{
				best = distance;
				nearest = centre;
			}
		}
	}
	vec2 moved = mix(at, nearest, pull) * 2.5f;
	return vec2(turn.x * moved.x - turn.y * moved.y, turn.y * moved.x + turn.x * moved.y);
}
// The share of the grid's tufts kept at a patch value: 1 / k_FieldPeak on average, more in the patches and less in
// the gaps by the clumping, by a contrast even about 0.5 so the mean is kept (grass_field::KeptShare)
float KeptShare(float patchValue, float clumping)
{
	float contrast = smoothstep(0.0f, 1.0f, patchValue);
	return (1.0f + clumping * (2.0f * contrast - 1.0f)) / k_FieldPeak;
}

// A tuft's size against the row's at a patch value: from `leastSize` in the gaps to 2 minus it in the densest patches by
// KeptShare's contrast, times `scale`, which holds the field's mean tuft area (grass_field::PatchSize)
float PatchSize(float patchValue, float leastSize, float scale)
{
	float contrast = smoothstep(0.0f, 1.0f, patchValue);
	return mix(leastSize, 2.0f - leastSize, contrast) * scale;
}

// A tuft's picture draw: its own even draw shifted by its patch's contrast, towards the fullest pictures in the patches
// and the sparsest in the gaps (the import orders them by their drawn area; grass_field::PictureDraw, k_PictureBias
// 0.3)
float PictureDraw(float draw, float patchValue)
{
	float contrast = smoothstep(0.0f, 1.0f, patchValue);
	return clamp(draw + 0.3f * (contrast - 0.5f), 0.0f, 0.9999f);
}

#endif // GRASS_FIELD_SH
