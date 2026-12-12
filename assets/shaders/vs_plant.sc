$input a_position, i_data0, i_data1, i_data2
$output v_texcoord0, v_color0

#include <bgfx_shader.sh>
#include "haze.sh"

// The mods' plants (docs/wiki/sdk/plants.md): an upright quad turned to face the camera about its upright, one an
// instance. a_position: the quad's corner, x -1 to 1 across, y 0 at the ground to 1 at the top. i_data0: xyz the
// plant's foot in the world, w its height; i_data1: x its width, y its shade (0 to 1), zw an offset of its top along
// the ground for a bend (the hand's bend, mod_plants_pass::HandBend); i_data2: a flat sprite's turn (its cosine and
// sine) and the land's slope under it along x and z, all 0 for an upright one
uniform vec4 u_plantRight; // xyz: the camera's right along the ground, of length 1
uniform vec4 u_plantView;  // xyz: the camera's place; w: the drawing distance

void main()
{
	vec3 foot = i_data0.xyz;
	vec3 toCamera = u_plantView.xyz - foot;
	float along = length(toCamera.xz);
	// the plants shrink to nothing over the last fifth of the drawing distance, so none pops in or out
	float fade = clamp((u_plantView.w - along) / max(0.2f * u_plantView.w, 0.001f), 0.0f, 1.0f);
	// seen from above, the upright leans back from the camera by up to three quarters, so its face still shows
	float elevation = max(toCamera.y, 0.0f) / max(length(toCamera), 0.001f);
	vec2 away = along > 0.001f ? -toCamera.xz / along : vec2(0.0f, 0.0f);
	vec3 up = normalize(vec3(away.x * 0.75f * elevation, 1.0f, away.y * 0.75f * elevation));
	float height = i_data0.w * fade;
	vec3 world = foot + u_plantRight.xyz * (a_position.x * 0.5f * i_data1.x * fade) + up * (a_position.y * height);
	world.xz += i_data1.zw * (a_position.y * fade);
	// a flat sprite lies on the land about its foot, turned by its turn, on the land's slope, a little above it
	if (dot(i_data2.xy, i_data2.xy) > 0.25f)
	{
		vec2 across = i_data2.xy;
		vec2 along = vec2(-i_data2.y, i_data2.x);
		vec2 offset = across * (a_position.x * 0.5f * i_data1.x * fade) + along * ((a_position.y - 0.5f) * height);
		world = vec3(foot.x + offset.x, foot.y + dot(i_data2.zw, offset) + 0.03f, foot.z + offset.y);
	}
	gl_Position = mul(u_viewProj, vec4(world, 1.0f));
	// v = 0 at the sprite's top row
	v_texcoord0 = vec4(a_position.x * 0.5f + 0.5f, 1.0f - a_position.y, i_data1.y, 0.0f);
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
