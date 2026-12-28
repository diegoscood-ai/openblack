$input a_position, i_data0
$output v_texcoord0, v_color0, v_landSpecular

#include <bgfx_shader.sh>

// The mods' grass (graphics::grass_field, docs/wiki/sdk/grass.md): a tuft an instance of the field round the camera,
// a cross of graphics::grass_field::k_Cards upright planes through its foot, evenly turned about it, each leaning a
// little along its face's normal, lit by the land's own light at its foot (the light the land draws there, smooth
// between the cell corners on the land's triangle, this frame's light and shadow stamps in it), then the distance haze
// at its foot, coloured from the ground under it at its root, swayed by the game's wind and bent by the
// hand's trail (nature_sway.sh).
// a_position: x across the card from -0.5 to 0.5, y up from 0 at the ground to 1, z the card's number in the cross.
// i_data0: xy its square of the field's grid as an offset from the camera's square (grass_field::BlockedRowsOf)

// MultiplyShift8 / AddSaturated: the GPU side of src/Graphics/ArgbColour.h, as vs_object.sc takes them
#include "argb_colour.sh"
SAMPLER2D(s_landLightTable, 2); // the landscape light table, 256 x 1
SAMPLER2D(s_landCells, 3);      // this frame's cells (land_light::Texels)
#include "land_light.sh"
#include "haze.sh"
#include "nature_sway.sh"
#include "nature_distance.sh"

// Each of the grass's pictures, three a row (the catch-all's first, then each liked row's): x its layer in the texture
// array, y the v of its top row in its layer (its bottom row at v 1), z the u of its right edge (its left at u 0), w its
// width over its height (graphics::plant_layers::Placed)
uniform vec4 u_grassPictures[24];
// Each row (the catch-all's first, then the liked rows' in their order): x its tufts' least height, y their most
// (metres, the size setting's), z how many pictures it has, w its density over the densest row's
uniform vec4 u_grassRows[8];
// Each liked row's likes, three a row (mod_habitat::Likes): the metres to fresh water's least and most, then to
// the sea's; the sand's share's least and most, then the slope's (degrees); the fertility's least and most, z its
// array's layer height, w which array (the rows of one picture size share one). An open end is past any value; up to
// seven rows (mod_habitat::k_MostShaderRows)
uniform vec4 u_grassLikes[21];
// x: the tufts' size in the patches' gaps against the row's (mod_grass::Grass::leastPatchSize); y: the most of the way a
// tuft is drawn into its tussock (mod_grass::Grass::pull); zw: 0
uniform vec4 u_grassPatches;
// x: the draw distance (metres from the camera along the ground: mod_grass::Grass::drawDistance, the player's); y: 1
// with paths or a painted vegetation over the land (s_habitatPaths read);
// z: the texture array's layer height (texels); w: the
// scale of the tufts' size by their patch (grass_field::PatchSizeScale)
uniform vec4 u_grassKind;
// The field (grass_field::RowsOf): xy the camera's square of its grid, z the grid's spacing (metres), w the clumping
// (mod_grass::Grass::clumping, the patches setting's: 0 even, 1 the most)
uniform vec4 u_grassField;
// The tufts' lean (radians), least and most in zw (grass_field::k_LeastLean, k_MostLean); xy 0
uniform vec4 u_grassRanges;
// the land's altitude under a tuft (LandAltitude) and its coast fade (the block texture's alpha), by which the field
// keeps off the sea
#include "land_altitude.sh"
SAMPLER2D(s_plantGround, 4); // the land's block texture (BlockTexture.h), as the land pass reads it
uniform vec4 u_plantGround;  // xy: the island extent's minimum x and z, zw: its maximum; all 0 without a block texture

#include "grass_field.sh"

// The habitat map (the habitat mod's include, docs/wiki/sdk/habitat.md#for-shaders: its ground, water and masks)
#include "habitat_at.sh"
// x: one over the map's side in metres, y: 1 with a map (0: every tuft kept as before), z: how many liked rows, w: 1
// when one of them reads the water (the water read only then)
uniform vec4 u_grassHabitat;
// The slope setting's falloff (mod_habitat::SlopeFalloffOf): x where the slope starts to thin the grass (degrees),
// y how much it has taken at 60; z 1 in the over rows' own draw (mod_grass::Grass::over), 0 in the others'
uniform vec4 u_grassSlope;

// The share of the grass a texel keeps (mod_habitat::CoverOf, step for step): off the buildings and fields (rising
// over 2 m from them), off sand (none from a share of 0.6), and by the slope: all up to the falloff's start, 1 - taken at
// 60, none at 75
float GrassCover(vec4 habitat)
{
	float built = habitat.r * 255.0f * 0.25f;
	float slope = habitat.a * 255.0f * 0.5f;
	float notBuilt = smoothstep(0.0f, 2.0f, built);
	float notSand = 1.0f - smoothstep(0.3f, 0.6f, habitat.g);
	float slopeCover = slope <= 60.0f ? 1.0f - (u_grassSlope.y * smoothstep(u_grassSlope.x, 60.0f, slope))
	                                  : (1.0f - u_grassSlope.y) * (1.0f - smoothstep(60.0f, 75.0f, slope));
	// steep and poor ground together (grey rock faces): from 25 degrees on, easing to 45, the cover takes the ground's
	// fertility too (mod_habitat::SteepPoorOf); not in the over rows' draw, whose rocky bushes grow there
	float steepPoor = mix(1.0f, habitat.b, smoothstep(25.0f, 45.0f, slope) * (1.0f - u_grassSlope.z));
	return notBuilt * notSand * slopeCover * steepPoor;
}
// The same but the sand: an over row's that grows on sand (on_sand, the cactus)
float GrassCoverOnSand(vec4 habitat)
{
	float built = habitat.r * 255.0f * 0.25f;
	float slope = habitat.a * 255.0f * 0.5f;
	float notBuilt = smoothstep(0.0f, 2.0f, built);
	float slopeCover = slope <= 60.0f ? 1.0f - (u_grassSlope.y * smoothstep(u_grassSlope.x, 60.0f, slope))
	                                  : (1.0f - u_grassSlope.y) * (1.0f - smoothstep(60.0f, 75.0f, slope));
	return notBuilt * slopeCover;
}

// A range's ease (mod_habitat::Ease): 1 within it, down to 0 over `ease` outside it by a smooth step
float LikeEase(float value, float least, float most, float ease)
{
	return value < least ? 1.0f - smoothstep(0.0f, ease, least - value)
	                     : (value > most ? 1.0f - smoothstep(0.0f, ease, value - most) : 1.0f);
}
// A liked row's weight at a texel (mod_habitat::WeightOf): its ranges' eases, the engine's fixed soft edges
float RowWeight(int liked, vec4 habitat, vec2 water)
{
	vec4 a = u_grassLikes[liked * 3];
	vec4 b = u_grassLikes[liked * 3 + 1];
	vec4 c = u_grassLikes[liked * 3 + 2];
	float slope = habitat.a * 255.0f * 0.5f;
	return LikeEase(water.x, a.x, a.y, 2.0f) * LikeEase(water.y, a.z, a.w, 10.0f) * LikeEase(habitat.g, b.x, b.y, 0.3f) *
	       LikeEase(slope, b.z, b.w, 5.0f) * LikeEase(habitat.b, c.x, c.y, 0.1f);
}

// The walkers' bend about the camera (src/Graphics/GrassBend.h, made by fs_grass_bend.sc): RG a ground point's push, 1
// the most; xy of u_grassBend the texture's corner (metres), z one over its side (metres), w 1 while it is drawn
SAMPLER2D(s_grassBend, 11);
uniform vec4 u_grassBend;
// Where the walkers near the camera bend a tuft's top, from its foot and height: none outside the texture
vec2 WalkerBend(vec2 foot, float height)
{
	if (u_grassBend.w <= 0.0f)
	{
		return vec2_splat(0.0f);
	}
	vec2 uv = (foot - u_grassBend.xy) * u_grassBend.z;
	if (uv.x <= 0.0f || uv.y <= 0.0f || uv.x >= 1.0f || uv.y >= 1.0f)
	{
		return vec2_splat(0.0f);
	}
	return texture2DLod(s_grassBend, uv, 0.0f).rg * (height * 0.6f);
}

// The planes of a tuft's cross (grass_field::k_Cards)
#define k_Cards 2.0f

// the land's light at a ground point, as the land draws it there
#include "land_light_at.sh"

void main()
{
	// the tuft's square of the grid fixed in the world, and its place in it, turn, size, lean, picture and pick hashed
	// from that square alone, so it keeps all of them as the ring follows the camera
	vec2 square = u_grassField.xy + i_data0.xy;
	vec3 first = FieldHash(vec3(square, 1.0f));
	vec3 second = FieldHash(vec3(square, 2.0f));
	vec3 third = FieldHash(vec3(square, 3.0f));
	vec2 place = (square + first.xy) * u_grassField.z;
	// kept by its patch at its own place, then drawn into its tussock
	float pullDraw = FieldHash(vec3(square, 4.0f)).x;
	float patchHere = PatchAt(place);
	bool dropped = third.z >= KeptShare(patchHere, u_grassField.w);
	place = ClusterPull(place, u_grassPatches.y * pullDraw);
	// a tuft its patch drops, or its pick past its share of the draw distance, is drawn as nothing: it goes now, before
	// its height, its light and its colour are worked out, off the screen as the end of this shader puts any tuft of no
	// size
	vec3 eye = mul(u_invView, vec4(0.0f, 0.0f, 0.0f, 1.0f)).xyz;
	float along = length(place - eye.xz);
	float share = NatureShare(along, u_grassKind.x);
	bool gone = dropped || NatureDrawnScale(third.x, share) <= 0.0f;
	// a tuft its patch keeps is kept by its habitat too, by the same draw: the map read only then, never for a tuft
	// already gone. Its row: the liked rows share the grass in their order (mod_habitat::SharesOf), picked by a
	// drift of 8 m fixed in the world, dithered by the square's own draw, so each row grows in drifts; the catch-all
	// takes the rest. Then kept by its row's density
	int row = 0;
	float kept = KeptShare(patchHere, u_grassField.w);
	// a sparse print's courtyard: thinner and shorter grass on it (mod_habitat::SparseCoverOf, SparseHeightOf)
	float shortened = 1.0f;
	if (!gone && u_grassHabitat.y > 0.0f)
	{
		vec2 at = HabitatUv(place, u_grassHabitat.x);
		vec4 habitat = HabitatGround(at);
		float cover = GrassCover(habitat);
		float coverOnSand = GrassCoverOnSand(habitat);
		// a path bares the grass by its strength, over 2 m from its edge (mod_habitat::NotPathOf), and the land's
		// painted vegetation scales it; a sparse print keeps 0.3 of it at 0.35 of its height (k_SparsePrintCover,
		// k_SparsePrintHeight), rising to all over the same 2 m
		if (u_grassKind.y > 0.5f)
		{
			vec4 masks = HabitatPaths(at);
			float masked = (1.0f - (masks.g * (1.0f - smoothstep(0.0f, 2.0f, masks.r * 255.0f * 0.25f)))) * masks.b;
			cover *= masked;
			coverOnSand *= masked;
			float onSparse = 1.0f - smoothstep(0.0f, 2.0f, masks.a * 255.0f * 0.25f);
			cover *= 1.0f - (0.7f * onSparse);
			coverOnSand *= 1.0f - (0.7f * onSparse);
			shortened = 1.0f - (0.65f * onSparse);
		}
		if (u_grassHabitat.z > 0.5f && max(cover, coverOnSand) > 0.0f)
		{
			vec2 water = u_grassHabitat.w > 0.5f ? HabitatWater(at).rg * (255.0f * 0.25f) : vec2_splat(63.75f);
			float draw = PatchNoise(place, 8.0f, 11.0f, vec2(0.6427876097f, 0.7660444431f)) +
			             (FieldHash(vec3(square, 5.0f)).x - 0.5f) * 0.2f;
			float left = 1.0f;
			float sum = 0.0f;
			// the over rows split a texel among those that like it (mod_habitat::OverSharesOf); the liked rows
			// take it in their order
			float overScale = 1.0f;
			if (u_grassSlope.z > 0.5f)
			{
				float total = 0.0f;
				for (int i = 0; i < 7; ++i)
				{
					if (float(i) < u_grassHabitat.z)
					{
						total += RowWeight(i, habitat, water);
					}
				}
				overScale = total > 1.0f ? 1.0f / total : 1.0f;
			}
			for (int i = 0; i < 7; ++i)
			{
				if (float(i) < u_grassHabitat.z)
				{
					float weight = RowWeight(i, habitat, water);
					float rowShare = u_grassSlope.z > 0.5f ? weight * overScale : min(weight, left);
					left -= rowShare;
					sum += rowShare;
					if (row == 0 && draw < sum)
					{
						row = i + 1;
					}
				}
			}
		}
		// in the over rows' own draw (u_grassSlope.z 1) a tuft their shares leave goes: they never draw the catch-all;
		// a row that grows on sand (its array value past 16) keeps its cover off the sand mask
		bool rowOnSand = row > 0 && u_grassLikes[(row - 1) * 3 + 2].w > 15.5f;
		float rowCover = rowOnSand ? coverOnSand : cover;
		gone = (u_grassSlope.z > 0.5f && row == 0) || third.z >= kept * rowCover * u_grassRows[row].w;
	}
	else if (!gone)
	{
		gone = u_grassSlope.z > 0.5f || third.z >= kept * u_grassRows[0].w;
	}
	if (gone)
	{
		gl_Position = vec4(2.0f, 2.0f, 2.0f, 1.0f);
		v_texcoord0 = vec4_splat(0.0f);
		v_color0 = vec4_splat(0.0f);
		v_landSpecular = vec3_splat(0.0f);
	}
	else
	{
		vec3 foot = vec3(place.x, LandAltitude(place), place.y);
		float turn = first.z * 6.28318530718f;
		// its height a triangle between the least and the most (the mean of two even draws: fewer at the ends) times its
		// patch's size (smaller in the gaps), its lean even
		float heightDraw = 0.5f * (second.x + third.y);
		float patchSize = PatchSize(patchHere, u_grassPatches.x, u_grassKind.w);
		vec4 rowOf = u_grassRows[row];
		vec4 clump = vec4(mix(rowOf.x, rowOf.y, heightDraw) * patchSize, mix(u_grassRanges.z, u_grassRanges.w, second.y),
		                  min(floor(PictureDraw(second.z, patchHere) * rowOf.z), max(rowOf.z - 1.0f, 0.0f)), third.x);
		vec4 picture = u_grassPictures[row * 3 + int(clump.z)];
		// the draw distance: all drawn up to its last fifth, then fewer and fewer, none past it, by the foot's distance from
		// the camera along the ground; each tuft by its own pick, grown in over the share above it (nature_distance.sh)
		float viewDepth = mul(u_view, vec4(foot, 1.0f)).z;
		float footDepth = max(viewDepth, 0.001f);
		float scale = NatureDrawnScale(clump.w, share);
		// none on the sea or in its shallows: shrunk away over the coast fade's last fifth, none where the land's block
		// texture shows the water at all; 1 without a block texture
		vec2 extent = u_plantGround.zw - u_plantGround.xy;
		vec4 ground = vec4_splat(0.0f); // the land's colour under the foot (its block texture, before its light); a: 0 without
		if (extent.x > 0.0f && extent.y > 0.0f)
		{
			vec4 texel = texture2DLod(s_plantGround, (foot.xz - u_plantGround.xy) / extent, 0.0f);
			ground = vec4(texel.rgb, 1.0f);
			float coast = texel.a;
			scale *= smoothstep(0.8f, 1.0f, coast);
		}
		float height = clump.x * scale * shortened;
		float width = height * picture.w;
		// the card's turn in the cross (the planes evenly turned through the clump's foot), and its lean along its face's
		// normal
		float card = a_position.z;
		float angle = turn + card * (3.14159265359f / k_Cards);
		vec2 across = vec2(cos(angle), sin(angle));
		vec2 facing = vec2(-across.y, across.x);
		float lean = clump.y;
		float up = a_position.y;
		vec3 world = foot + vec3(across.x, 0.0f, across.y) * (a_position.x * width) +
		             vec3(facing.x * sin(lean), cos(lean), facing.y * sin(lean)) * (up * height);
		// the game's wind sways the card's top and the hand's trail bends it, from the clump's foot and whole height; the
		// walkers near the camera bend it too (the bend texture, read only for a card's top), the sum at most 0.6 of
		// its height
		vec2 bend = TrailBend(foot.xz, height);
		if (up > 0.0f)
		{
			vec2 walkers = WalkerBend(foot.xz, height);
			if (dot(walkers, walkers) > 0.0f)
			{
				bend += walkers;
				float most = height * 0.6f;
				float bendLength = length(bend);
				if (bendLength > most)
				{
					bend *= most / bendLength;
				}
			}
		}
		world.xz += (WindSway(foot.xz, height) + bend) * up;
		gl_Position = mul(u_viewProj, vec4(world, 1.0f));
		// a clump drawn as nothing has no fragments
		if (scale <= 0.0f)
		{
			gl_Position = vec4(2.0f, 2.0f, 2.0f, 1.0f);
		}
		// the picture over the card, standing on its layer's bottom edge (v 1)
		// the picture's mip level from the tuft's own height on the screen, the same whichever way its card faces: its
		// picture's texels tall over its pixels tall
		float drawnPixels = max(height * u_proj[1][1] * 0.5f * u_viewRect.w / footDepth, 1.0e-3f);
		// (each row's array's layer height: the catch-all's in u_grassKind, a liked row's with its likes)
		float layerHeight = row == 0 ? u_grassKind.z : u_grassLikes[(row - 1) * 3 + 2].z;
		float texelsTall = (1.0f - picture.y) * layerHeight;
		float level = max(log2(max(texelsTall / drawnPixels, 1.0f)), 0.0f);
		// the layer, and the row's array in steps of 64 (fs_grass.sc picks the array by it; the rows of one picture size
		// share one)
		float arrayValue = row == 0 ? 0.0f : u_grassLikes[(row - 1) * 3 + 2].w;
		float arrayOf = arrayValue - (16.0f * floor(arrayValue / 16.0f));
		v_texcoord0 = vec4((a_position.x + 0.5f) * picture.z, mix(1.0f, picture.y, up), picture.x + 64.0f * arrayOf, level);

		// the land's own light at the foot, as the land under the tuft is lit; no colour boost and no tint before the haze
		vec3 landSpecular = vec3_splat(0.0f);
		vec3 landDiffuse = LandLightAt(foot.xz, landSpecular);
		vec3 objectColour = landDiffuse / 255.0f;
		vec3 specular = landSpecular / 255.0f;
		objectColour = min(objectColour, vec3_splat(1.0f));
		// the distance haze once at its place (haze.sh): none with the key off or closer than near; otherwise the colour
		// (c f) >> 8 per byte, the specular + the rounded haze colour, saturated
		if (u_haze.w > 0.0f && !(viewDepth < u_haze.x))
		{
			float hazeT = HazeT(viewDepth);
			objectColour = ApplyHazeDiffuse(floor(objectColour * 255.0f + 0.5f), HazeFactor(hazeT)) / 255.0f;
			specular = HazeAddSaturated(floor(specular * 255.0f + 0.5f), HazeColour(hazeT)) / 255.0f;
		}
		// its colour: the ground's under it at its root, fading to its picture's own at its tip, both lit (the picture
		// times v_color0.rgb plus v_landSpecular, both linear up the card). Not shaded by the model light, as the land is
		// not; without a block texture the picture's own
		v_color0 = vec4(objectColour, 1.0f);
		v_landSpecular = specular;
		if (ground.a > 0.5f)
		{
			float rootShare = 1.0f - up;
			v_color0 = vec4(objectColour * (1.0f - rootShare), 1.0f);
			v_landSpecular = specular + ground.rgb * objectColour * rootShare;
		}
	}
}
