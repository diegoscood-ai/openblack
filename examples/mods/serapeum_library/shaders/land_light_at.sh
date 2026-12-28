// The land's light at a ground point, the one way the mods' shaders read it (docs/wiki/sdk/grass.md#its-light): a
// mod shader that lights a thing standing on the land reads it here, and one drawn as part of the land takes the land
// pass's own interpolated light; never a sampling of its own (one value a cell would show the land's cell grid where the
// light changes). Before including: land_light.sh (with s_landCells and
// s_landLightTable) and land_altitude.sh (the height map, for the cells' split bits)
#ifndef LAND_LIGHT_AT_SH
#define LAND_LIGHT_AT_SH

// The land's light at a ground point as the land draws it there: its cell's four corners, each the land light table at
// the corner cell's luminosity and its colour, read through the cell's own block as the land's vertices are, then
// interpolated over the land's triangle under the point (the diagonal the cell's split bit chooses), as the GPU
// interpolates the land's vertex light. xyz the diffuse and the specular through `specular`, bytes 0..255; off the map
// the land's cells of no block, as LandLightFour's
vec3 LandLightAt(vec2 xz, out vec3 specular)
{
	vec2 position = (xz - u_cellMap.xy) * 0.1f;
	vec2 cell = floor(position);
	vec2 f = position - cell;
	vec2 global = cell + LandFirstCell();
	vec2 block = floor(global / 16.0f);
	vec2 inBlock = global - block * 16.0f;
	bool offMap = any(lessThan(cell, vec2_splat(0.0f))) || any(greaterThanEqual(cell, u_cellMap.zw));
	vec4 none = vec4(0.0f, 0.0f, 0.0f, 255.0f);
	vec4 c00 = offMap ? none : LandBlockCell(block, inBlock);
	vec4 c01 = offMap ? none : LandBlockCell(block, inBlock + vec2(0.0f, 1.0f));
	vec4 c10 = offMap ? none : LandBlockCell(block, inBlock + vec2(1.0f, 0.0f));
	vec4 c11 = offMap ? none : LandBlockCell(block, inBlock + vec2(1.0f, 1.0f));
	vec3 d00 = LandTable(c00.a);
	vec3 d01 = LandTable(c01.a);
	vec3 d10 = LandTable(c10.a);
	vec3 d11 = LandTable(c11.a);
	// the split bit from the height map (land_altitude.sh's): unsplit cells are cut along (0, 0)-(1, 1), split ones
	// along (0, 1)-(1, 0); on each triangle the light is planar through its three corners
	bool split = !offMap && texelFetch(s_heightmap, ivec2(cell), 0).g > 2.5f;
	vec3 lit;
	if (!split)
	{
		if (f.x > f.y)
		{
			lit = d00 + (d10 - d00) * f.x + (d11 - d10) * f.y;
			specular = c00.rgb + (c10.rgb - c00.rgb) * f.x + (c11.rgb - c10.rgb) * f.y;
		}
		else
		{
			lit = d00 + (d01 - d00) * f.y + (d11 - d01) * f.x;
			specular = c00.rgb + (c01.rgb - c00.rgb) * f.y + (c11.rgb - c01.rgb) * f.x;
		}
	}
	else if (f.x + f.y > 1.0f)
	{
		lit = d11 + (d01 - d11) * (1.0f - f.x) + (d10 - d11) * (1.0f - f.y);
		specular = c11.rgb + (c01.rgb - c11.rgb) * (1.0f - f.x) + (c10.rgb - c11.rgb) * (1.0f - f.y);
	}
	else
	{
		lit = d00 + (d10 - d00) * f.x + (d01 - d00) * f.y;
		specular = c00.rgb + (c10.rgb - c00.rgb) * f.x + (c01.rgb - c00.rgb) * f.y;
	}
	return lit;
}

#endif // LAND_LIGHT_AT_SH
