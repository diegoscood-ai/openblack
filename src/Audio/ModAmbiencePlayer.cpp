/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModAmbiencePlayer.h"

#include <algorithm>

#include <fmt/format.h>

#include "Audio/Device/Device.h"

using namespace openblack;
using namespace openblack::audio;

ModAmbiencePlayer::~ModAmbiencePlayer()
{
	Clear();
}

void ModAmbiencePlayer::Clear()
{
	for (const auto& playing : _playing)
	{
		if (device::IsOpen())
		{
			device::StopSource(playing.source);
			device::DeleteSource(playing.source);
			device::DeleteBuffer(playing.buffer);
		}
	}
	_playing.clear();
}

void ModAmbiencePlayer::Set(std::vector<Ambience> ambiences)
{
	Clear();
	if (!device::IsOpen())
	{
		return;
	}
	for (auto& ambience : ambiences)
	{
		const auto channels = ambience.sound.channels;
		if ((channels != 1 && channels != 2) || ambience.sound.sampleRate == 0 || ambience.sound.samples.empty())
		{
			continue;
		}
		const auto layout = channels == 1 ? ChannelLayout::Mono : ChannelLayout::Stereo;
		const auto buffer = device::CreateBuffer(layout, ambience.sound.samples, static_cast<int>(ambience.sound.sampleRate));
		const auto source = device::CreateSource();
		device::SetSourceBuffer(source, buffer);
		device::SetSourceLooping(source, true);
		// heard where the listener is, as the game's own atmos loops
		device::SetSourceRelative(source, true);
		device::SetSourcePosition(source, glm::vec3(0.0f));
		device::SetSourceGain(source, 0.0f);
		device::PlaySource(source);
		const double frames = static_cast<double>(ambience.sound.samples.size()) / channels;
		_playing.push_back({.id = std::move(ambience.id),
		                    .place = ambience.place,
		                    .volume = ambience.volume,
		                    .seconds = frames / static_cast<double>(ambience.sound.sampleRate),
		                    .buffer = buffer,
		                    .source = source});
	}
}

std::vector<std::string> ModAmbiencePlayer::Turn(const std::array<float, k_AtmosTypeCount>& volumes, float sky,
                                                 float mainVolume, double seconds)
{
	std::vector<std::string> lines;
	if (!device::IsOpen())
	{
		return lines;
	}
	for (size_t p = 0; p < _playing.size(); ++p)
	{
		auto& playing = _playing[p];
		// the ambiences of its place, in their order, and which of them plays now: a whole loop each, the first's long
		size_t count = 0;
		size_t own = 0;
		double loop = 0.0;
		for (size_t o = 0; o < _playing.size(); ++o)
		{
			if (_playing[o].place != playing.place)
			{
				continue;
			}
			if (count == 0)
			{
				loop = _playing[o].seconds;
			}
			if (o == p)
			{
				own = count;
			}
			++count;
		}
		const bool itsTurn = mod_ambience::TurnOf(count, seconds, loop) == own;
		const float share = mod_ambience::TargetOf(playing.place, volumes, sky);
		const float target = itsTurn ? share * playing.volume : 0.0f;
		playing.level = mod_ambience::StepTowards(playing.level, target);
		device::SetSourceGain(playing.source, playing.level * std::clamp(mainVolume, 0.0f, 1.0f));
		// a line as it starts to be heard or falls silent, its place and its zones' share
		constexpr float k_Heard = 0.001f;
		const bool heard = playing.level > k_Heard;
		if (heard != playing.heard)
		{
			lines.push_back(fmt::format("ambience {} {} ({}, its zones at {:.2f}{})", playing.id, heard ? "starts" : "stops",
			                            mod_ambience::WordOf(playing.place), share, itsTurn ? "" : ", another's turn"));
			playing.heard = heard;
		}
	}
	return lines;
}
