/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstdint>

#include <array>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <entt/entity/fwd.hpp>

namespace openblack::ecs::systems
{

/// The pictures of the player's creature for its web page (docs/wiki/creature/players-creature.md#the-creatures-files;
/// the rules in creature_web_page). The game thinks about a picture in the creature's turn, of the frame on the screen,
/// and writes it into the profile's folder once the renderer gives it back. The five captions last as long as the
/// program, as the game sets them once as it starts. With no profile kept (a run of the checks) it asks for nothing and
/// writes nothing.
class CreatureWebPageSystemInterface
{
public:
	/// What the renderer did with the pictures of the screen asked for
	struct Screens
	{
		/// The picture made for a name (empty if the frame was too small), when it is back
		std::function<std::optional<std::vector<uint8_t>>(const std::string& name)> take;
		/// Whether the renderer gave up the picture asked for under a name
		std::function<bool(const std::string& name)> failed;
	};

	virtual ~CreatureWebPageSystemInterface() = default;

	/// In the turn of the local player's creature, after the page: whether it takes a picture
	virtual void CreatureTurn(entt::entity creature) = 0;
	/// The names of the pictures to ask of the next frame drawn (those asked while the frame on the screen was not kept),
	/// given once
	[[nodiscard]] virtual std::vector<std::string> TakeRequests() = 0;
	/// Each frame, after the renderer reads the frame: each picture that is back is written to its file
	virtual void CollectPictures(const Screens& screens) = 0;
	/// The captions of the five pictures, each none until a picture is taken for it (the page shows the game's text for
	/// none)
	[[nodiscard]] virtual const std::array<std::optional<std::u16string>, 5>& GetCaptions() const = 0;
};

} // namespace openblack::ecs::systems
