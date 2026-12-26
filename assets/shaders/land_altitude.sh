#ifndef LAND_ALTITUDE_SH
#define LAND_ALTITUDE_SH

// The GPU side of src/3D/LandMorph.h: the original's land altitude (on the CPU, LandIsland::HeightAt) and the
// melting of the morphable objects (they follow the land under them as they are drawn). Wiki:
// docs/wiki/rendering/meshes-and-lod.md, "Meshes stuck to the ground". The CPU and this one must stay the same, step
// for step.

// a shader whose stage 1 is taken binds the height map at stage 7 (LAND_ALTITUDE_HEIGHTMAP_AT_7), and one that
// declares u_islandExtent itself says so (LAND_ALTITUDE_EXTENT_DECLARED)
#ifdef LAND_ALTITUDE_HEIGHTMAP_AT_7
SAMPLER2D(s_heightmap, 7);
#else
SAMPLER2D(s_heightmap, 1); // per cell: r = altitude (height units), g = split bit + 2 where the cell's block is
                           // (LandIsland::CreateHeightMap)
#endif
#ifndef LAND_ALTITUDE_EXTENT_DECLARED
uniform vec4 u_islandExtent;
#endif

// The land altitude (LandIsland::HeightAt), in its 16.16 integer arithmetic: the MapCoords of the point (x 6553.6,
// truncated), the cell and its 16-bit fractions, then the landscape triangle under the point. Each cell is split along
// the diagonal its split bit chooses and the fourth corner is extrapolated from the other three, so the bilinear blend
// is planar on that triangle; next to the sea (base corner <= 4) heights of 3 or less count as 0. 0 off the map and
// where the cell has no block.
float LandAltitude(vec2 xz)
{
	int fixedX = int(xz.x * 6553.6f);
	int fixedZ = int(xz.y * 6553.6f);
	ivec2 firstCell = ivec2(floor(u_islandExtent.xy * 0.1f + 0.5f));
	ivec2 size = ivec2(floor((u_islandExtent.zw - u_islandExtent.xy) * 0.1f + 0.5f)) + ivec2(1, 1);
	ivec2 cell = ivec2(fixedX >> 16, fixedZ >> 16) - firstCell;
	if (fixedX < 0 || fixedZ < 0 || cell.x < 0 || cell.y < 0 || cell.x >= size.x - 1 || cell.y >= size.y - 1)
	{
		return 0.0f;
	}
	vec2 base = texelFetch(s_heightmap, cell, 0).rg;
	if (base.g < 1.5f)
	{
		return 0.0f;
	}
	int v00 = int(base.r);
	int v01 = int(texelFetch(s_heightmap, cell + ivec2(0, 1), 0).r);
	int v10 = int(texelFetch(s_heightmap, cell + ivec2(1, 0), 0).r);
	int v11 = int(texelFetch(s_heightmap, cell + ivec2(1, 1), 0).r);
	if (v00 <= 4)
	{
		v00 = v00 > 3 ? v00 : 0;
		v01 = v01 > 3 ? v01 : 0;
		v10 = v10 > 3 ? v10 : 0;
		v11 = v11 > 3 ? v11 : 0;
	}
	int c00 = v00;
	int c01 = v01;
	int c10 = v10;
	int c11 = v11;
	int fracX = fixedX & 65535;
	int fracZ = fixedZ & 65535;
	if (base.g > 2.5f)
	{
		if (fracZ > 65535 - fracX)
		{
			c00 = v10 + v01 - v11;
		}
		else
		{
			c11 = v10 + v01 - v00;
		}
	}
	else if (fracX > fracZ)
	{
		c01 = v00 + v11 - v10;
	}
	else
	{
		c10 = v00 + v11 - v01;
	}
	int fx = fracX >> 8;
	int fz = fracZ >> 8;
	int atX1 = (c11 - c10) * fz + (c10 << 8);
	int atX0 = (c01 - c00) * fz + (c00 << 8);
	int height = (((atX1 - atX0) * fx) >> 8) + atX0;
	return float(height) * 0.67f * (1.0f / 256.0f);
}

// The melting: delta = (H(w) - H(origin)) x (1 / scale),
// added to the model vertex's y before the object's matrix, so in the world it is localY x delta / scale, with localY
// the drawn matrix's column 1 (its up axis) and scale the object's scale. The object's own altitude over the
// land (a pile sinking, a field's food) is kept. `world` is the vertex in the world without the delta. An upright
// object (column 1 = (0, s, 0)) gets y += H(w) - H(origin) exactly; the one tilted user is the ripe field's sway
// (a shear of column 1 along z), which also moves along z, as in the original.
vec3 LandMeltingBy(vec3 world, float delta, vec3 localY, float scale)
{
	if (localY.x == 0.0f && localY.z == 0.0f)
	{
		world.y += delta;
		return world;
	}
	return world + localY * (delta / scale); // the original multiplies by 1 / scale
}

vec3 LandMelting(vec3 world, vec2 origin, vec3 localY, float scale)
{
	return LandMeltingBy(world, LandAltitude(world.xz) - LandAltitude(origin), localY, scale);
}

// A model moved off the place it was made on is melted as it was there (land_morph::MeltPlace, MeltPoint): `axes` holds
// the x, z of that placement's columns 0 and 2, `origin` its origin's x, z and column 1's; the delta is taken at the
// point the model vertex had there, in MeltPoint's order of sums, against the land under that origin
float LandMeltDeltaAt(vec3 modelVertex, vec4 axes, vec4 origin)
{
	float x = modelVertex.z * axes.z;
	x = x + modelVertex.y * origin.z;
	x = x + modelVertex.x * axes.x;
	x = x + origin.x;
	float z = modelVertex.x * axes.y;
	z = z + modelVertex.z * axes.w;
	z = z + modelVertex.y * origin.w;
	z = z + origin.y;
	return LandAltitude(vec2(x, z)) - LandAltitude(origin.xy);
}

#endif // LAND_ALTITUDE_SH
