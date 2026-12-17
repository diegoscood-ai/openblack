// The mods' plants' sway (docs/wiki/sdk/plants.md): the game's wind and the hand's trail moving a plant's top, the
// GPU side of mod_plants_pass::WindSway and TrailBend, shared by the sprites (vs_plant.sc) and the meshes
// (vs_plant_mesh.sc)
#ifndef PLANT_SWAY_SH
#define PLANT_SWAY_SH

uniform vec4 u_plantHand[8];     // the hand's trail (mod_plants_pass::HandTrail): xy a sample's point, z how high above the
                                 // ground, w its weight (exp(-4 x its age))
uniform vec4 u_plantHandMove[8]; // xy a sample's speed along the ground (m/s)
uniform vec4 u_plantHandBend;    // x the bend's radius (m), y its strength (1 the full), z the samples' count
uniform vec4 u_plantWind;  // xy: the game's wind along the ground (m/s); z: its gusts' place (0 to 1); w: the strength

// Where a plant's top moves in the wind, from its foot along the ground and its height (mod_plants_pass::WindSway): it
// leans downwind by 0.03 of its height for each m/s, at most 0.35, scaled by the strength; gusts 12 m apart along the
// wind give the last 0.4 of it
vec2 WindSway(vec2 foot, float height)
{
	float speed = length(u_plantWind.xy);
	if (speed <= 0.0f || u_plantWind.w <= 0.0f)
	{
		return vec2(0.0f, 0.0f);
	}
	vec2 downwind = u_plantWind.xy / speed;
	float lean = min(0.35f, 0.03f * speed) * u_plantWind.w;
	float gust = 0.5f * (1.0f + sin(6.28318530718f * (dot(foot, downwind) / 12.0f - u_plantWind.z)));
	return downwind * (lean * (0.6f + 0.4f * gust) * height);
}

// Where the hand's trail bends a plant's top, from its foot and height (mod_plants_pass::TrailBend, HandBend): the
// longest of the samples' bends, each away from its point and along its speed, the more the nearer and the lower (none
// from 4 m up; fully along from 10 m/s), at most 0.6 of its height, times its weight
vec2 TrailBend(vec2 foot, float height)
{
	vec2 best = vec2(0.0f, 0.0f);
	float bestLength = 0.0f;
	float radius = u_plantHandBend.x;
	float strength = u_plantHandBend.y;
	if (radius <= 0.0f || strength <= 0.0f)
	{
		return best;
	}
	for (int i = 0; i < 8; ++i)
	{
		if (float(i) >= u_plantHandBend.z)
		{
			break;
		}
		vec4 trail = u_plantHand[i];
		vec2 away = foot - trail.xy;
		float off = length(away);
		if (off >= radius || trail.z >= 4.0f)
		{
			continue;
		}
		float nearness = (1.0f - off / radius) * (1.0f - max(trail.z, 0.0f) / 4.0f);
		vec2 from = off > 0.0001f ? away / off : vec2(0.0f, 0.0f);
		vec2 velocity = u_plantHandMove[i].xy;
		float speed = length(velocity);
		vec2 along = speed > 0.0001f ? (velocity / speed) * min(speed / 10.0f, 1.0f) : vec2(0.0f, 0.0f);
		vec2 bend = (from + along) * (nearness * strength * height * 0.6f);
		float most = height * 0.6f;
		float bendLength = length(bend);
		if (bendLength > most)
		{
			bend *= most / bendLength;
		}
		bend *= trail.w;
		bendLength = length(bend);
		if (bendLength > bestLength)
		{
			best = bend;
			bestLength = bendLength;
		}
	}
	return best;
}

#endif // PLANT_SWAY_SH
