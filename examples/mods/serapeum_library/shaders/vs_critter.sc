$input a_position, i_data0, i_data1, i_data2, i_data3
$output v_texcoord0, v_texcoord1, v_color0, v_landLight, v_landSpecular

#include <bgfx_shader.sh>
#include "haze.sh"

SAMPLER2D(s_landLightTable, 2); // the landscape light table, 256 x 1
SAMPLER2D(s_landCells, 3);      // this frame's cells (land_light::Texels)
#include "land_light.sh"

// The mods' critters (docs/wiki/sdk/critters.md): a quad of one frame of their animation's atlas, one an instance,
// drawn as the plants' sprites are (fs_plant.sc: cut out, in the land's light, hazed). a_position: the quad's corner,
// x -1 to 1 across, y 0 to 1 up. i_data0: xyz the critter's place (a flying one's middle, a grasshopper's foot, an ant
// column's middle), w its size; i_data1: its frame's box in the atlas (u, v, width, height); i_data2: x how it faces (0
// the camera, 1 upright turning about the vertical only, 2 lying on the land), y 1 to draw it mirrored, z its share of
// its size (0 none drawn); i_data3: a lying one's turn (cosine and sine) and the land's slope under it along x and z
// (mod_critters_pass::RowOf)
uniform vec4 u_critterRight; // xyz: the camera's right, of length 1
uniform vec4 u_critterUp;    // xyz: the camera's up, of length 1
uniform vec4 u_critterView;  // xyz: the camera's place

void main()
{
	vec3 place = i_data0.xyz;
	float size = i_data0.w * i_data2.z;
	vec3 world;
	// the corner's place across the picture, -1 to 1 (a body's edge at its width)
	float quadX = a_position.x;
	if (i_data2.x > 2.5f)
	{
		// a winged critter: its body a flat strip (i_data3.z its width of the picture's, 0 to 1), its two wings hinged at
		// the body's edges along its turn's (-sin, cos), each turned up about its edge by the row's angle (i_data2.w),
		// mirrored, so they beat together; a corner with z -1 or 1 is the body's left or right edge; in the air, on no
		// slope
		vec2 across = i_data3.xy;
		vec2 along = vec2(-i_data3.y, i_data3.x);
		float body = 0.5f * i_data3.z * size;
		float side = a_position.x < 0.0f || a_position.z < -0.5f ? -1.0f : 1.0f;
		bool edge = abs(a_position.z) > 0.5f;
		float reach = edge ? 0.0f : max(0.5f * size - body, 0.0f);
		vec2 spread = across * (side * (body + reach * cos(i_data2.w))) + along * ((a_position.y - 0.5f) * size);
		world = vec3(place.x + spread.x, place.y + reach * sin(i_data2.w), place.z + spread.y);
		quadX = edge ? a_position.z * i_data3.z : a_position.x;
	}
	else if (i_data2.x > 1.5f)
	{
		// on the land about its place, turned by its turn, on the land's slope, a little above it (8 cm: far off, the
		// depth's precision hides a quad nearer the land)
		vec2 across = i_data3.xy;
		vec2 along = vec2(-i_data3.y, i_data3.x);
		vec2 offset = across * (a_position.x * 0.5f * size) + along * ((a_position.y - 0.5f) * size);
		world = vec3(place.x + offset.x, place.y + dot(i_data3.zw, offset) + 0.08f, place.z + offset.y);
	}
	else if (i_data2.x > 0.5f)
	{
		// upright on its foot, across the camera's right along the ground
		vec2 toCamera = u_critterView.xz - place.xz;
		float along = length(toCamera);
		vec3 right = along > 0.001f ? vec3(toCamera.y / along, 0.0f, -toCamera.x / along) : vec3(1.0f, 0.0f, 0.0f);
		world = place + right * (a_position.x * 0.5f * size) + vec3(0.0f, a_position.y * size, 0.0f);
	}
	else
	{
		// facing the camera about its middle
		world = place + u_critterRight.xyz * (a_position.x * 0.5f * size) + u_critterUp.xyz * ((a_position.y - 0.5f) * size);
	}
	gl_Position = mul(u_viewProj, vec4(world, 1.0f));
	// v = 0 at the frame's top row; mirrored across for one that faces the other way
	float across01 = quadX * 0.5f + 0.5f;
	across01 = i_data2.y > 0.5f ? 1.0f - across01 : across01;
	v_texcoord0 = vec4(i_data1.x + across01 * i_data1.z, i_data1.y + (1.0f - a_position.y) * i_data1.w, 0.0f, 1.0f);
	// no ground's colour taken (fs_plant.sc's tint off)
	v_texcoord1 = vec4(1.0f, 1.0f, 1.0f, 0.0f);
	// the land's light under it, as a plant's at its foot, and the haze there, as an object's at its origin
	vec3 specular;
	v_landLight = LandLightBilinear(place.xz, specular) / 255.0f;
	v_landSpecular = specular / 255.0f;
	float depth = mul(u_view, vec4(place, 1.0f)).z;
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
