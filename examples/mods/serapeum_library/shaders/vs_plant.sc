$input a_position, i_data0, i_data1, i_data2, i_data3
$output v_texcoord0, v_texcoord1, v_color0, v_landLight, v_landSpecular

#include <bgfx_shader.sh>
#include "haze.sh"

SAMPLER2D(s_landLightTable, 2); // the landscape light table, 256 x 1
SAMPLER2D(s_landCells, 3);      // this frame's cells (land_light::Texels)
#include "land_light.sh"
SAMPLER2D(s_plantGround, 4); // the land's block texture (BlockTexture.h), as the land pass reads it
uniform vec4 u_plantGround;  // xy: the island extent's minimum x and z, zw: its maximum; all 0 without a block texture

// The mods' plants (docs/wiki/sdk/plants.md): an upright quad turned to face the camera about its upright, one an
// instance. a_position: the quad's corner, x -1 to 1 across, y 0 at the ground to 1 at the top. i_data0: xyz the
// plant's foot in the world, w its height; i_data1: x its width, y its shade (0 to 1), zw an offset of its top along
// the ground for a bend (the hand's bend, mod_plants_pass::HandBend); i_data2: a plane's or a flat sprite's turn (its
// cosine and sine), then a plane's lean of its upright along x and z, or the land's slope under a flat sprite along x
// and z (mod_plants_pass::PlaneOf, LyingOf), all 0 for a billboard; i_data3: x the plant's pick (0 to 1), by which it is
// thinned out, yzw its footprints' share now, before its last change and when that came (PlacedPlant::print)
uniform vec4 u_plantRight; // xyz: the camera's right along the ground, of length 1
uniform vec4 u_plantView;  // xyz: the camera's place; w: the drawing distance
uniform vec4 u_plantPrints; // x: the plants' clock (seconds); y: how long a share takes to fade; z: 1, or -1 with the
                            // footprints left out
uniform vec4 u_plantThin;  // x: the budget's share; y: the share of the drawing distance the thinning starts at; z: the
                           // share of the plants left at the drawing distance (mod_plants_pass::DistanceShare); w: the
                           // band below the cut the plants grow in across (mod_plants_pass::k_ThinBand)
#include "plant_sway.sh"
uniform vec4 u_plantShape; // x: the kind's shape, 0 a billboard facing the camera, 1 a plane turned by its plant, 2 flat;
                           // y: 1 for a kind that grows only on dark ground (mod_plants::DarkGround); z: 1 for a kind in
                           // the shallows, drawn with the land's coast alpha at its foot; w: unused (0)

// Whether the land's colour is dark ground: grey to black (low saturation and low value), or brown (mod_plants::DarkGround)
bool DarkGround(vec3 colour)
{
	float most = max(colour.r, max(colour.g, colour.b));
	float delta = most - min(colour.r, min(colour.g, colour.b));
	float saturation = most > 0.0f ? delta / most : 0.0f;
	if (most < 0.35f && saturation < 0.35f)
	{
		return true;
	}
	if (delta <= 0.0f || most != colour.r)
	{
		return false;
	}
	// a red-led hue, from red towards yellow
	float hue = 60.0f * ((colour.g - colour.b) / delta);
	return hue >= 15.0f && hue <= 45.0f && saturation >= 0.2f && most <= 0.65f;
}

// Whether the land's colour is near white, as a drawing printed on the land is: a tinted sprite takes no colour from it
// (mod_plants::NearWhite)
bool NearWhite(vec3 colour)
{
	float most = max(colour.r, max(colour.g, colour.b));
	float least = min(colour.r, min(colour.g, colour.b));
	return most >= 0.8f && (most - least) / most <= 0.2f;
}

void main()
{
	vec3 foot = i_data0.xyz;
	vec3 toCamera = u_plantView.xyz - foot;
	float along = length(toCamera.xz);
	// the plants shrink to nothing over the last fifth of the drawing distance, so none pops in or out
	float fade = clamp((u_plantView.w - along) / max(0.2f * u_plantView.w, 0.001f), 0.0f, 1.0f);
	// fewer plants farther off, and no more than the budget's share: a plant whose pick is not below its share is drawn
	// as nothing (mod_plants_pass::DistanceShare, Drawn)
	float distanceAlong = clamp((length(toCamera) / max(u_plantView.w, 0.001f) - u_plantThin.y) / (1.0f - u_plantThin.y),
	                            0.0f, 1.0f);
	float share = (1.0f - (1.0f - u_plantThin.z) * distanceAlong) * u_plantThin.x;
	// none on a footprint (a building's, a field's, a print's), fewer and smaller across its margin, rising smoothly to
	// all (mod_plants::FootprintRamp), the plant's own share faded from its last (mod_plants_pass::PrintShareNow)
	float printShare = 1.0f;
	if (u_plantPrints.z > 0.0f)
	{
		float faded = clamp((u_plantPrints.x - i_data3.w) / u_plantPrints.y, 0.0f, 1.0f);
		printShare = smoothstep(0.0f, 1.0f, mix(i_data3.z, i_data3.y, faded));
	}
	// (and across a band below the cut it grows in from nothing, mod_plants_pass::ThinScale: a moving share grows or
	// shrinks the plants at the cut over frames instead of switching them; u_plantThin.w the band, 0 the hard cut)
	float cut = share * printShare;
	float band = clamp((cut - i_data3.x) / max(u_plantThin.w * cut, 0.000001f), 0.0f, 1.0f);
	fade = i_data3.x < cut ? fade * printShare * smoothstep(0.0f, 1.0f, band) : 0.0f;
	// the land's own colour at the foot, its block texture's, for the leaves of a tinted sprite and the kinds of dark
	// ground (a: 1 where there is one)
	vec2 extent = u_plantGround.zw - u_plantGround.xy;
	vec4 ground = vec4(1.0f, 1.0f, 1.0f, 0.0f);
	// the land's coast alpha at the foot (its block texture's alpha, fs_terrain.sc's landAlpha): the plant in the
	// shallows fades into the sea behind as the land there does; 1 without a block texture
	float coast = 1.0f;
	if (extent.x > 0.0f && extent.y > 0.0f)
	{
		vec4 block = texture2DLod(s_plantGround, (foot.xz - u_plantGround.xy) / extent, 0.0f);
		ground = vec4(block.rgb, 1.0f);
		coast = block.a;
		// none taken from a near-white drawing on the land: the sprite keeps its own colour there
		if (NearWhite(ground.rgb))
		{
			ground.a = 0.0f;
		}
	}
	v_texcoord1 = ground;
	// a kind of dark ground is drawn to nothing elsewhere, and where the land has no block texture to tell
	if (u_plantShape.y > 0.5f && !(ground.a > 0.5f && DarkGround(ground.rgb)))
	{
		fade = 0.0f;
	}
	float height = i_data0.w * fade;
	// a billboard: across the camera's right, its upright leaning back from a camera above by up to three quarters, so
	// its face still shows; a plane: across its own turn, its upright leaning by its own lean, whatever the camera
	vec3 right = u_plantRight.xyz;
	vec3 up;
	if (u_plantShape.x > 0.5f)
	{
		right = vec3(i_data2.x, 0.0f, i_data2.y);
		up = normalize(vec3(i_data2.z, 1.0f, i_data2.w));
	}
	else
	{
		float elevation = max(toCamera.y, 0.0f) / max(length(toCamera), 0.001f);
		vec2 away = along > 0.001f ? -toCamera.xz / along : vec2(0.0f, 0.0f);
		up = normalize(vec3(away.x * 0.75f * elevation, 1.0f, away.y * 0.75f * elevation));
	}
	vec3 world = foot + right * (a_position.x * 0.5f * i_data1.x * fade) + up * (a_position.y * height);
	world.xz += i_data1.zw * (a_position.y * fade);
	// the game's wind sways an upright sprite's top and the hand's trail bends it (a flat one is laid below, unswayed)
	world.xz += (WindSway(foot.xz, height) + TrailBend(foot.xz, height)) * a_position.y;
	// a flat sprite lies on the land about its foot, turned by its turn, on the land's slope, a little above it
	if (u_plantShape.x > 1.5f)
	{
		vec2 across = i_data2.xy;
		vec2 along = vec2(-i_data2.y, i_data2.x);
		vec2 offset = across * (a_position.x * 0.5f * i_data1.x * fade) + along * ((a_position.y - 0.5f) * height);
		world = vec3(foot.x + offset.x, foot.y + dot(i_data2.zw, offset) + 0.03f, foot.z + offset.y);
	}
	gl_Position = mul(u_viewProj, vec4(world, 1.0f));
	// v = 0 at the sprite's top row
	// w: the coast alpha it is drawn with, for a kind in the shallows (u_plantShape.z), else 1
	v_texcoord0 = vec4(a_position.x * 0.5f + 0.5f, 1.0f - a_position.y, i_data1.y, u_plantShape.z > 0.5f ? coast : 1.0f);
	// the land's light at the plant's foot, as a model's (bilinear): its diffuse, and its specular (the cells' colour),
	// which the land and the models add over their lit colour
	vec3 specular;
	v_landLight = LandLightBilinear(foot.xz, specular) / 255.0f;
	v_landSpecular = specular / 255.0f;
	// the haze at the plant's foot, as an object's at its origin: rgb its colour, a its factor
	float depth = mul(u_view, vec4(foot, 1.0f)).z;
	if (u_haze.w > 0.0f && !(depth < u_haze.x))
	{
		float t = HazeT(depth);
		v_color0 = vec4(HazeColour(t) / 255.0f, HazeFactor(t) / 256.0f);
	}
	else
	{
		v_color0 = vec4(0.0f, 0.0f, 0.0f, 1.0f);
	}
}
