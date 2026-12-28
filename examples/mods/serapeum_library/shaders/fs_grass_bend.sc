$input v_texcoord0, v_color0

#include <bgfx_shader.sh>

// The grass's bend texture, one frame's step (src/Graphics/GrassBend.h, grass_bend::PushAt step for step): each texel,
// 0.5 m of the ground about the camera, keeps the push the grass's tufts there take, RG along x and z (1 the most, 0.6
// of a tuft's height). It takes the last frame's push at its ground point, faded, against each bender's (a villager,
// an animal, the creature), the longest kept: a bender pushes the texels within its radius away from its centre and
// along its speed (fully along from 10 m/s), the more the nearer
SAMPLER2D(s_grassBendLast, 0); // the texture as the last frame left it
// xy: the texture's corner (metres, its least x and z), z: its texels' side (metres), w: how many benders
uniform vec4 u_grassBendArea;
// x: the share of the push kept since the last frame (grass_bend::FadeOver), y: the strength (the grass mod's bend),
// zw: the texels the corner moved by since the last frame
uniform vec4 u_grassBendFrame;
// the benders, two rows each (grass_bend::k_MostBenders): xy the place along the ground, z the radius; xy the speed
uniform vec4 u_grassBenders[240];

void main()
{
	ivec2 texel = ivec2(floor(gl_FragCoord.xy));
	ivec2 last = texel + ivec2(u_grassBendFrame.zw);
	vec2 best = vec2_splat(0.0);
	// (nothing kept on the first frame, whose last target was never written: not read at all, so nothing it holds counts)
	if (u_grassBendFrame.x > 0.0 && last.x >= 0 && last.y >= 0 && last.x < 256 && last.y < 256)
	{
		best = texelFetch(s_grassBendLast, last, 0).rg * u_grassBendFrame.x;
	}
	float bestLength = length(best);
	vec2 ground = u_grassBendArea.xy + (vec2(texel) + vec2_splat(0.5)) * u_grassBendArea.z;
	for (int i = 0; i < 120; ++i)
	{
		if (float(i) >= u_grassBendArea.w)
		{
			break;
		}
		vec4 bender = u_grassBenders[i * 2];
		vec2 away = ground - bender.xy;
		float off = length(away);
		if (bender.z <= 0.0 || off >= bender.z)
		{
			continue;
		}
		float nearness = 1.0 - (off / bender.z);
		vec2 from = off > 0.0001 ? away / off : vec2_splat(0.0);
		vec2 velocity = u_grassBenders[i * 2 + 1].xy;
		float speed = length(velocity);
		vec2 along = speed > 0.0001 ? (velocity / speed) * min(speed / 10.0, 1.0) : vec2_splat(0.0);
		vec2 push = (from + along) * (nearness * u_grassBendFrame.y);
		float pushLength = length(push);
		if (pushLength > 1.0)
		{
			push = push / pushLength;
		}
		float kept = min(pushLength, 1.0);
		if (kept > bestLength)
		{
			best = push;
			bestLength = kept;
		}
	}
	gl_FragColor = vec4(best, 0.0, 1.0);
}
