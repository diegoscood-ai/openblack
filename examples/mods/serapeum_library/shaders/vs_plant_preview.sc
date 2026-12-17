$input a_position, i_data0, i_data1, i_data2
$output v_texcoord0, v_color0

#include <bgfx_shader.sh>

// The Mods tab's preview of a plant kind (Graphics/ModPlantPreview.h): an upright plane of its own turn, or a square
// lying flat (the ground's patch), one an instance, in the previews' own view (reversed Z). a_position: the quad's
// corner, x -1 to 1 across, y 0 to 1 up. i_data0: xyz its foot, w its height (a flat one's length); i_data1: x its
// width, yz its turn's cosine and sine, w 1 for one lying flat (the ground's patch, a flat kind's plant); i_data2: rgb the colour it is drawn in, a 1 for a
// plant that sways (mod_plants::PreviewPlant)
uniform vec4 u_previewWind; // xy: the wind's direction along the ground, z: its lean (of the height), w: the seconds

void main()
{
	vec3 foot = i_data0.xyz;
	float height = i_data0.w;
	vec3 world;
	if (i_data1.w > 0.5f)
	{
		vec3 across = vec3(i_data1.y, 0.0f, i_data1.z);
		vec3 along = vec3(-i_data1.z, 0.0f, i_data1.y);
		world = foot + across * (a_position.x * 0.5f * i_data1.x) + along * ((a_position.y - 0.5f) * height);
	}
	else
	{
		vec3 across = vec3(i_data1.y, 0.0f, i_data1.z);
		world = foot + across * (a_position.x * 0.5f * i_data1.x) + vec3(0.0f, a_position.y * height, 0.0f);
		// a gentle wind, gusts coming and going along it, as the plants on the land sway
		float gust = 0.6f + 0.2f * (1.0f + sin(u_previewWind.w * 2.6f + dot(foot.xz, u_previewWind.xy)));
		world.xz += u_previewWind.xy * (u_previewWind.z * gust * height * a_position.y * i_data2.a);
	}
	gl_Position = mul(u_viewProj, vec4(world, 1.0f));
	v_texcoord0 = vec4(a_position.x * 0.5f + 0.5f, 1.0f - a_position.y, 0.0f, 0.0f);
	v_color0 = vec4(i_data2.rgb, 1.0f);
}
