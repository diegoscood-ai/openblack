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

// Each of the grass's pictures: x its layer in the texture array, y the v of its top row in its layer (its bottom row at
// v 1), z the u of its right edge (its left at u 0), w its width over its height (graphics::plant_layers::Placed)
uniform vec4 u_grassPictures[3];
// x: the tufts' size in the patches' gaps against the row's (mod_grass::Grass::leastPatchSize); y: the most of the way a
// tuft is drawn into its tussock (mod_grass::Grass::pull); zw: 0
uniform vec4 u_grassPatches;
// x: the draw distance (metres from the camera along the ground: mod_grass::Grass::drawDistance, the player's); y: how
// many pictures the grass has; z: the texture array's layer height (texels); w: the
// scale of the tufts' size by their patch (grass_field::PatchSizeScale)
uniform vec4 u_grassKind;
// The field (grass_field::RowsOf): xy the camera's square of its grid, z the grid's spacing (metres), w the clumping
// (mod_grass::Grass::clumping, the patches setting's: 0 even, 1 the most)
uniform vec4 u_grassField;
// The tufts' height (metres) and lean (radians), least and most (the grass's row, grass_field::k_LeastLean, k_MostLean)
uniform vec4 u_grassRanges;
// the land's altitude under a tuft (LandAltitude) and its coast fade (the block texture's alpha), by which the field
// keeps off the sea
#include "land_altitude.sh"
SAMPLER2D(s_plantGround, 4); // the land's block texture (BlockTexture.h), as the land pass reads it
uniform vec4 u_plantGround;  // xy: the island extent's minimum x and z, zw: its maximum; all 0 without a block texture

#include "grass_field.sh"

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
	if (dropped || NatureDrawnScale(third.x, share) <= 0.0f)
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
		vec4 clump = vec4(mix(u_grassRanges.x, u_grassRanges.y, heightDraw) * patchSize,
		                  mix(u_grassRanges.z, u_grassRanges.w, second.y),
		                  min(floor(PictureDraw(second.z, patchHere) * u_grassKind.y), max(u_grassKind.y - 1.0f, 0.0f)), third.x);
		vec4 picture = u_grassPictures[int(clump.z)];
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
		float height = clump.x * scale;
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
		// the game's wind sways the card's top and the hand's trail bends it, from the clump's foot and whole height
		world.xz += (WindSway(foot.xz, height) + TrailBend(foot.xz, height)) * up;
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
		float texelsTall = (1.0f - picture.y) * u_grassKind.z;
		float level = max(log2(max(texelsTall / drawnPixels, 1.0f)), 0.0f);
		v_texcoord0 = vec4((a_position.x + 0.5f) * picture.z, mix(1.0f, picture.y, up), picture.x, level);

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
