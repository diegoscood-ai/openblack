/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include "CreatureWebPageSystem.h"

#include <algorithm>
#include <utility>

#include <fmt/format.h>
#include <spdlog/spdlog.h>

#include "Camera/Camera.h"
#include "Common/HelpText.h"
#include "Creature/CreatureAttention.h"
#include "Creature/CreatureWebPage.h"
#include "ECS/Components/CreatureBody.h"
#include "ECS/Components/CreatureMind.h"
#include "ECS/Components/CreatureNeeds.h"
#include "ECS/Components/CreaturePictures.h"
#include "ECS/Components/Transform.h"
#include "ECS/Registry.h"
#include "FileSystem/FileSystemInterface.h"
#include "GameClock.h"
#include "InfoConstants.h"
#include "Locator.h"

using namespace openblack;
using namespace openblack::ecs::systems;
using namespace openblack::ecs::components;

namespace
{

/// What the creature's plan does: its action, its desire and its priority. With no plan, the last plan's action, no
/// desire and no priority
struct PlanNow
{
	uint32_t action {0};
	std::optional<size_t> desire;
	float priority {0.0f};
};

PlanNow PlanOf(const CreatureMindState* mind)
{
	if (mind == nullptr)
	{
		return {};
	}
	const auto& planner = mind->planner;
	if (!planner.current.has_value())
	{
		return {.action = planner.lastAction.value_or(0)};
	}
	return {.action = planner.current->action,
	        .desire = static_cast<size_t>(planner.current->desire),
	        .priority = planner.current->priority};
}

/// What a picture of an action is worth, by the action's row of the game's tables
float PictureWorth(uint32_t action)
{
	if (!Locator::infoConstants::has_value())
	{
		return 0.0f;
	}
	const auto& actions = Locator::infoConstants::value().creatureAction;
	return action < actions.size() ? actions.at(action).snapshotPriority : 0.0f;
}

} // namespace

CreatureWebPageSystem::CreatureWebPageSystem(filesystem::FileSystemInterface* fileSystem, PlayerFolder playerFolder,
                                             AskShownFrame askShownFrame)
    : _fileSystem(fileSystem)
    , _playerFolder(std::move(playerFolder))
    , _askShownFrame(std::move(askShownFrame))
{
}

void CreatureWebPageSystem::CreatureTurn(entt::entity creature)
{
	if (!Locator::entitiesRegistry::has_value())
	{
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	auto* animation = registry.Valid(creature) ? registry.TryGet<CreatureAnimation>(creature) : nullptr;
	const auto* at = animation != nullptr ? registry.TryGet<const Transform>(creature) : nullptr;
	if (at == nullptr || !Locator::camera::has_value())
	{
		return;
	}
	// The moment of the creature's action is used up by this turn's thought
	const bool moment = std::exchange(animation->actionMoment, false);
	auto& kept = registry.AllOf<CreaturePictures>(creature) ? registry.Get<CreaturePictures>(creature)
	                                                        : registry.Assign<CreaturePictures>(creature);
	const auto plan = PlanOf(registry.TryGet<const CreatureMindState>(creature));
	const auto turn = game_clock::Turn();
	const auto& camera = Locator::camera::value();
	const creature_web_page::Chance chance {
	    .lookedAt = creature_attention::IsLookingAt(camera.GetOrigin(), camera.GetFocus(), at->position),
	    .seconds = creature_attention::WholeSeconds(turn - kept.lastTurn, game_clock::MsPerTurn()),
	    .actionMoment = moment,
	    .action = plan.action,
	};
	if (!creature_web_page::TakesPicture(kept.pictures, chance))
	{
		return;
	}
	const auto* needs = registry.TryGet<const CreatureNeeds>(creature);
	const auto age = needs != nullptr ? needs->needs.age : 0U;
	const auto score = creature_web_page::Score(PictureWorth(plan.action), plan.priority, age);
	const auto number = creature_web_page::Keep(kept.pictures, {.score = score, .age = age, .action = plan.action});
	// The next thought waits more than ten seconds, whether the creature keeps this picture or not
	kept.lastTurn = turn;
	if (!number.has_value())
	{
		return;
	}
	_captions.at(*number) = creature_web_page::Caption(helptext::Get(creature_web_page::CaptionText(plan.desire)));
	if (const auto log = spdlog::get("game"))
	{
		SPDLOG_LOGGER_DEBUG(log, "The creature's picture {} is taken: action {}, score {}", *number, plan.action, score);
	}
	const auto folder = _playerFolder ? _playerFolder() : std::nullopt;
	if (!folder.has_value() || _fileSystem == nullptr)
	{
		return;
	}
	// The picture is of the frame on the screen, as the game reads its screen at once; when that frame was not kept, of
	// the next frame drawn
	auto name = _askShownFrame ? _askShownFrame(&creature_web_page::TakePicture) : std::nullopt;
	if (!name.has_value())
	{
		name = fmt::format("{}creature-picture-{}", graphics::ScreenPictures::k_Prefix, _asked++);
		_requests.push_back(*name);
	}
	_waiting.push_back({.name = std::move(*name), .folder = *folder, .number = *number});
}

std::vector<std::string> CreatureWebPageSystem::TakeRequests()
{
	return std::exchange(_requests, {});
}

void CreatureWebPageSystem::CollectPictures(const Screens& screens)
{
	std::erase_if(_waiting, [this, &screens](const WaitingPicture& waiting) {
		const auto picture = screens.take ? screens.take(waiting.name) : std::nullopt;
		if (!picture.has_value())
		{
			return screens.failed && screens.failed(waiting.name);
		}
		const auto jpeg =
		    creature_web_page::EncodeJpeg(*picture, creature_web_page::k_PictureWidth, creature_web_page::k_PictureHeight);
		if (!jpeg.empty() && _fileSystem->MakeFolder(waiting.folder))
		{
			const auto path = waiting.folder / creature_web_page::PictureFile(waiting.number);
			if (_fileSystem->WriteFile(path, jpeg) == filesystem::FileSystemInterface::WriteResult::Written)
			{
				if (const auto log = spdlog::get("game"))
				{
					SPDLOG_LOGGER_DEBUG(log, "The creature's picture is written to {}", path.generic_string());
				}
			}
		}
		return true;
	});
}
