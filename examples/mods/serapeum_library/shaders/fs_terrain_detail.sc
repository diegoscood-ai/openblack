$input v_texcoord0, v_texcoord1, v_weight, v_materialID0, v_materialID1, v_materialBlend, v_shoreFade, v_smallBumpFade, v_landLight, v_landSpecular, v_worldXZ

// The land with a retexture mod's ground at its own size (docs/wiki/sdk/land-textures.md#detail), drawn in the base
// fs_terrain's place only while the retexture role is on: the base's land as fs_terrain draws it, with the block
// texture's colour carried over to the mod's pictures of the materials the block texture mixed at each texel
// (land_detail, whose functions are this shader's twin). The rest is fs_terrain's own, kept step for step.

#include <bgfx_shader.sh>

SAMPLER2D(s2_smallBump, 2);
SAMPLER2DARRAY(s9_lowResPages, 9);
SAMPLER2D(s10_blockTexture, 10);
SAMPLER2DARRAY(s11_detailHigh, 11);  // the mod's pictures of the materials it changed, at their side, with mips
SAMPLER2DARRAY(s12_detailLow, 12);   // the land's 256 by 256 materials as the block texture paints with them, with mips
SAMPLER2D(s13_detailTable, 13);      // 256 wide: a row per country (level -> m0, m1, coefficient low, high), then the
                                     // cone weights (i * 16 + j -> four corners'), then each material's repeats and
                                     // its layer in s11 plus 1 (0: not changed)
SAMPLER2D(s14_detailCells, 14);      // the cell map's cells: altitude low, high, country, 255 for open sea
SAMPLER2D(s15_detailNoise, 15);      // the land's 256 by 256 noise, [x * 256 + z] as rows of x
uniform vec4 u_blockTile;
uniform vec4 u_blockTileDebug;
uniform vec4 u_blockTexture;
uniform vec4 u_islandExtent;
uniform vec4 u_skyAndBump;
uniform vec4 u_terrainPass;
uniform vec4 u_cellMap; // xy: world position of the map's first cell, zw: map size in cells
uniform vec4 u_detail;  // x: the countries in the table, y: the table's rows, z: the pictures' side

vec3 ShadeLand(vec3 colour, vec3 landLight)
{
	return colour * landLight * u_terrainPass.x;
}

// a texel of the table, at column c and row r
vec4 DetailTable(float c, float r)
{
	return texture2DLod(s13_detailTable, vec2((c + 0.5f) / 256.0f, (r + 0.5f) / u_detail.y), 0.0f);
}

// a cell of the map, its altitude in height units and its country; w 1 for open sea
vec4 DetailCell(vec2 cell)
{
	vec4 c = texture2DLod(s14_detailCells, (cell + 0.5f) / u_cellMap.zw, 0.0f) * 255.0f;
	return vec4(c.x + c.y * 256.0f, c.z, 0.0f, c.w > 127.5f ? 1.0f : 0.0f);
}

// a material's part of the detail: its share times the mod's picture (the land's own where the mod did not change
// it) repeated as the material's repeats say, and the land's own as the block texture painted it, at the block place
// `uv` (z across, x down, as the materials' rows run); `lods` the pictures' and the land's own mip levels there, once
// repeated (worked out where the derivatives are, before any branch)
void AddMaterial(float material, float share, vec2 uv, vec2 lods, inout vec3 high, inout vec3 low)
{
	if (share <= 0.0f)
	{
		return;
	}
	vec4 own = floor(DetailTable(material, u_detail.x + 1.0f) * 255.0f + 0.5f);
	float repeats = max(own.x, 1.0f);
	float more = log2(repeats);
	vec3 picture = own.y > 0.5f ? texture2DArrayLod(s11_detailHigh, vec3(uv * repeats, own.y - 1.0f), max(lods.x + more, 0.0f)).rgb
	                            : texture2DArrayLod(s12_detailLow, vec3(uv * repeats, material), max(lods.y + more, 0.0f)).rgb;
	high += share * picture;
	low += share * texture2DArrayLod(s12_detailLow, vec3(uv, material), 0.0f).rgb;
}

// the colour of the block texture at the fragment, carried over to the mod's pictures (land_detail::DetailColour):
// the materials of the texel the block texture painted there, each corner country's two by its cone weight and its
// level's coefficient (land_detail::TexelShares); `worldXZ` the fragment's place
vec3 DetailColour(vec3 block, vec2 worldXZ, vec2 lods)
{
	vec2 position = (worldXZ - u_cellMap.xy) * 0.1f;
	vec2 cell = floor(position);
	if (any(lessThan(cell, vec2_splat(0.0f))) || any(greaterThanEqual(cell + 1.0f, u_cellMap.zw)))
	{
		return block;
	}
	vec2 inCell = min(floor((position - cell) * 16.0f), vec2_splat(15.0f));
	vec4 c0 = DetailCell(cell);
	if (c0.w > 0.5f)
	{
		return block;
	}
	vec4 c1 = DetailCell(cell + vec2(0.0f, 1.0f));
	vec4 c2 = DetailCell(cell + vec2(1.0f, 1.0f));
	vec4 c3 = DetailCell(cell + vec2(1.0f, 0.0f));
	vec4 weights = floor(DetailTable(inCell.x * 16.0f + inCell.y, u_detail.x).rgba * 255.0f + 0.5f);
	float h = dot(weights, vec4(c0.x, c1.x, c2.x, c3.x));
	if (h < 256.0f)
	{
		return block;
	}
	// the texel's place in its block's 256 by 256, in the noise as in the materials
	vec2 inBlock = mod(cell, vec2_splat(16.0f)) * 16.0f + inCell;
	float noise = floor(texture2DLod(s15_detailNoise, vec2((inBlock.y + 0.5f) / 256.0f, (inBlock.x + 0.5f) / 256.0f), 0.0f).r *
	                        255.0f + 0.5f);
	float level = min(floor(h / 256.0f) + noise, 255.0f);
	// the block place, continuous across the land
	vec2 uv = position.yx / 16.0f;
	vec3 high = vec3_splat(0.0f);
	vec3 low = vec3_splat(0.0f);
	vec4 countries = vec4(c0.y, c1.y, c2.y, c3.y);
	for (int k = 0; k < 4; ++k)
	{
		float w = k == 0 ? weights.x : (k == 1 ? weights.y : (k == 2 ? weights.z : weights.w));
		float country = k == 0 ? countries.x : (k == 1 ? countries.y : (k == 2 ? countries.z : countries.w));
		vec4 entry = floor(DetailTable(level, min(country, u_detail.x - 1.0f)) * 255.0f + 0.5f);
		float first = min(entry.z + entry.w * 256.0f, 256.0f);
		if (entry.x == entry.y)
		{
			AddMaterial(entry.x, w * 256.0f, uv, lods, high, low);
		}
		else
		{
			AddMaterial(entry.x, w * first, uv, lods, high, low);
			AddMaterial(entry.y, w * (256.0f - first), uv, lods, high, low);
		}
	}
	// the block with the pictures' difference from the land's own added, scaled by the block's brightness over the
	// land's own (the shares out of 255 x 256 cancel in it): a footprint or a shadow painted over keeps its own colour
	float lowSum = max(low.x + low.y + low.z, 3.0f * 65280.0f / 32.0f);
	float brightness = (block.x + block.y + block.z) * 65280.0f / lowSum;
	return clamp(block + (high - low) * (brightness / 65280.0f), 0.0f, 1.0f);
}

void main()
{
	float smallBumpMapStrength = u_skyAndBump.z;

	vec2 coastUv = (v_worldXZ - u_islandExtent.xy) / (u_islandExtent.zw - u_islandExtent.xy);
	vec4 block = texture2D(s10_blockTexture, coastUv);
	// the pictures' mip levels at the fragment, from the block place's derivatives (sampled below inside branches)
	vec2 blockUv = v_worldXZ.yx * (0.1f / 16.0f);
	float texelsPerUv = max(length(dFdx(blockUv)), length(dFdy(blockUv)));
	vec2 lods = vec2(log2(max(texelsPerUv * u_detail.z, 1e-6f)), log2(max(texelsPerUv * 256.0f, 1e-6f)));
	vec4 col = vec4(DetailColour(block.rgb, v_worldXZ, lods), 1.0f);

	col.rgb = ShadeLand(col.rgb, v_landLight);
	vec3 landLit = col.rgb;

	vec4 smallBump = texture2D(s2_smallBump, v_texcoord0.xy * 12.0f);
	smallBump.rgb *= v_smallBumpFade.x;
	float bumpAlpha = smallBump.a * v_smallBumpFade.y * smallBumpMapStrength;

	float landAlpha = u_blockTexture.y > 0.5f ? block.a : 1.0f;

	col.rgb = (col.rgb + v_landSpecular) * landAlpha * (1.0f - bumpAlpha) + (smallBump.rgb + v_landSpecular) * bumpAlpha;
	float transmitted = (1.0f - landAlpha) * (1.0f - bumpAlpha);

	if (u_blockTile.x > 0.5f)
	{
		vec4 tile = texture2DArray(s9_lowResPages, vec3(v_texcoord0.zw, u_blockTile.y));
		vec3 tileLit = ShadeLand(tile.rgb, v_landLight) + v_landSpecular;
		if (u_blockTile.x > 2.5f)
		{
			col.rgb = tileLit * tile.a * (1.0f - bumpAlpha) + (smallBump.rgb + v_landSpecular) * bumpAlpha;
			transmitted = (1.0f - tile.a) * (1.0f - bumpAlpha);
		}
		else if (u_blockTile.x < 1.5f)
		{
			col.rgb = tileLit * tile.a;
			transmitted = 1.0f - tile.a;
		}
		else
		{
			float tileAlpha = tile.a * v_texcoord1.z;
			vec3 land = (landLit + v_landSpecular) * landAlpha;
			land = tileLit * tileAlpha + land * (1.0f - tileAlpha);
			col.rgb = land * (1.0f - bumpAlpha) + (smallBump.rgb + v_landSpecular) * bumpAlpha;
			transmitted = (1.0f - landAlpha) * (1.0f - tileAlpha) * (1.0f - bumpAlpha);
		}
	}
	if (u_blockTileDebug.x > 0.5f && u_blockTile.x > 0.5f)
	{
		vec3 tint = u_blockTile.x < 1.5f ? vec3(1.0f, 0.0f, 0.0f) : vec3(0.0f, 0.0f, 1.0f);
		col.rgb = mix(col.rgb, tint, 0.4f * (1.0f - transmitted));
	}

	gl_FragColor = vec4(col.rgb, 1.0f - transmitted);
}
