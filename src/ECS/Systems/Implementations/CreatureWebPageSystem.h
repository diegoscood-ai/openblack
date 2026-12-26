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
#include <filesystem>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "ECS/Systems/CreatureWebPageSystemInterface.h"
#include "Graphics/ScreenshotCapture.h"

#if !defined(LOCATOR_IMPLEMENTATIONS)
#error "Locator interface implementations should only be included in Locator.cpp"
#endif

namespace openblack::filesystem
{
class FileSystemInterface;
}

namespace openblack::ecs::systems
{

/// The pictures of the player's creature, written into the current profile's folder through the file system service
class CreatureWebPageSystem final: public CreatureWebPageSystemInterface
{
public:
	/// The player's folder of the current profile, or none when no profile is kept
	using PlayerFolder = std::function<std::optional<std::filesystem::path>()>;
	/// Asks the renderer for a picture of the frame on the screen: the name it comes back under, or none when the frame
	/// on the screen was not kept
	using AskShownFrame = std::function<std::optional<std::string>(graphics::ScreenPicturer picturer)>;

	/// Through the file system (which outlives this system; none writes nothing)
	CreatureWebPageSystem(filesystem::FileSystemInterface* fileSystem, PlayerFolder playerFolder, AskShownFrame askShownFrame);

	void CreatureTurn(entt::entity creature) override;
	[[nodiscard]] std::vector<std::string> TakeRequests() override;
	void CollectPictures(const Screens& screens) override;
	[[nodiscard]] const std::array<std::optional<std::u16string>, 5>& GetCaptions() const override { return _captions; }

private:
	struct WaitingPicture
	{
		std::string name;
		/// The profile's folder as the picture was asked, which it goes into once back, as the game reads its screen at
		/// once
		std::filesystem::path folder;
		uint32_t number;
	};

	filesystem::FileSystemInterface* _fileSystem;
	PlayerFolder _playerFolder;
	AskShownFrame _askShownFrame;
	std::array<std::optional<std::u16string>, 5> _captions;
	std::vector<WaitingPicture> _waiting;
	std::vector<std::string> _requests;
	uint32_t _asked {0};
};

} // namespace openblack::ecs::systems
