/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "HandMagicFX.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

#include <entt/core/hashed_string.hpp>
#include <fmt/format.h>
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <spdlog/spdlog.h>

#include "3D/FrameAnim.h"
#include "3D/L3DMesh.h"
#include "3D/ObjectMatrix.h"
#include "Audio/Audio.h"
#include "Camera/Camera.h"
#include "Creature/CreatureTurnPose.h"
#include "ECS/Components/Alpha.h"
#include "ECS/Components/Hand.h"
#include "ECS/Components/HandFxPart.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/ObjectColour.h"
#include "ECS/Components/SpellSeed.h"
#include "ECS/Components/Transform.h"
#include "ECS/Registry.h"
#include "ECS/Systems/DynamicsSystemInterface.h"
#include "ECS/Systems/HandMagicStateInterface.h"
#include "ECS/Systems/HandSystemInterface.h"
#include "ECS/Systems/MagicSystemInterface.h"
#include "ECS/Systems/ParticleSystemInterface.h"
#include "ECS/ToBeDeleted.h"
#include "Enums.h"
#include "FileSystem/FileSystemInterface.h"
#include "Graphics/ArgbColour.h"
#include "Gui/GameInterface.h"
#include "InfoConstants.h"
#include "Locator.h"
#include "Magic/Core/SpellSeed.h"
#include "Magic/Gestures/PowerUpSystem.h"
#include "Magic/Hand/HandBandRules.h"
#include "Magic/MagicTables.h"
#include "Magic/TribalPowerSpin.h"
#include "Particles/ParticleEffect.h"
#include "Particles/ParticleManager.h"
#include "Particles/ParticleTypes.h"
#include "Particles/Rules/SurfRevol.h"
#include "Resources/Loaders.h"
#include "Resources/ResourceManager.h"
#include "Resources/ResourcesInterface.h"
#include "Resources/SharedAssets.h"

using namespace openblack;
using namespace openblack::magic;
using namespace openblack::ecs::components;

namespace
{
/// Power_Up_Band.L3d, the same shared mesh as the worship icons' power-up band
constexpr auto k_BandMesh = resources::shared_assets::k_PowerUpBandMesh;

// The hand effect's constants
constexpr float k_BandScale = 10.0f;
constexpr uint8_t k_TemporaryAlpha1 = 120;
constexpr uint8_t k_TemporaryAlpha0 = 20;
constexpr uint8_t k_PermanentAlpha1 = 130;
constexpr uint8_t k_PermanentAlpha0 = 20;
constexpr float k_BandDuration = 0.85f;
constexpr float k_FlyScale = 4.0f; ///< The distance in front of the camera (inferred; no near + 0.2 clamp)
constexpr float k_FlyShrink = 0.5f;
constexpr float k_GlowAlpha = 0.8f;  ///< The glow's target alpha
constexpr float k_GlowRate = -20.0f; ///< Frames per second
constexpr int k_GlowFrames = 32;
constexpr int k_MaxPermanentBands = 5;
constexpr int k_TribeCount = 9;

/// One power-up ring on the hand
struct Band
{
	entt::entity entity {entt::null}; ///< The band's mesh
	int index {0};
	float angle {0.0f};
	float time {0.0f};
	float start {0.0f};
	float duration {0.0f};
	uint8_t alpha0 {0};
	uint8_t alpha1 {0};
	bool permanent {false};
	bool done {false};
	bool reverse {false};
};

struct HandFxState
{
	std::vector<Band> permanent; ///< The newest first
	std::vector<Band> temporary; ///< The newest first
	float glowAlpha {0.0f};
	float glowFrame {0.0f};
	float chargeTimer {0.0f};
	bool wasCharging {false};
	bool charging {false};
	glm::vec2 glowUv {0.0f};
	// The in-hand effect
	uint32_t inHandEffect {0};
	entt::entity inHandSeed {entt::null};
	bool inHandAtBone {false};
	glm::vec3 inHandPoint {0.0f}; ///< where the effect was last put
	/// the particle type of the in-hand effect's file
	ParticleType inHandType {ParticleType::None};
	// The tribes' names: the ring round the hand, and the columns rising from where miracles were cast
	std::optional<tribal_spin::Runner> tribalRing;
	std::vector<tribal_spin::Runner> tribalColumns;
};

/// The interface the tribes' names are read and written with; it stays when a land is loaded
struct HandFxText
{
	const gui::GameInterface* interface {nullptr};
};

/// The hand effect's own id as a sound channel owner, given out when it is first asked for. It lasts the whole game, as
/// a land load leaves it
struct HandFxSoundOwner
{
	std::optional<uint32_t> id;
};

/// The miracles' service's hand magic state, which every part of the hand's look lives in
ecs::systems::HandMagicStateInterface& HandMagic()
{
	if (!Locator::magicSystem::has_value())
	{
		std::fputs("magic::hand_fx: no miracles' service in the locator (Locator::magicSystem)\n", stderr);
		std::abort();
	}
	return Locator::magicSystem::value().HandMagic();
}

/// The bands, the glow and the in-hand effect
HandFxState& Fx()
{
	return HandMagic().Get<HandFxState>();
}

/// The interface of the tribes' names, none until the game has one
const gui::GameInterface* TextInterface()
{
	if (!Locator::magicSystem::has_value())
	{
		return nullptr;
	}
	return Locator::magicSystem::value().HandMagic().Get<HandFxText>().interface;
}

/// The tribe's name, from its help text ("Celtic Power" to "Tibetan Power"), empty without an interface
std::u16string TribalPowerName(int tribe)
{
	const auto* interface = TextInterface();
	if (interface == nullptr || tribe < 0 || tribe >= k_TribeCount)
	{
		return {};
	}
	return std::u16string(interface->GetTexts().Get(fmt::format("HELP_TEXT_TRIBEPOWER_{:02}", tribe + 1)));
}

/// A player's colour, opaque
glm::u8vec4 TribalPowerColour(PlayerNames player)
{
	const uint32_t rgb = particles::surf_revol::PlayerColour(static_cast<int>(player));
	return {static_cast<uint8_t>(argb_colour::Red(rgb)), static_cast<uint8_t>(argb_colour::Green(rgb)),
	        static_cast<uint8_t>(argb_colour::Blue(rgb)), 255};
}

/// The rings and columns a step on; a column that is over goes
void StepTribalPower(HandFxState& state, float seconds)
{
	if (!state.tribalRing.has_value() && state.tribalColumns.empty())
	{
		return;
	}
	tribal_spin::Runner::Frame frame;
	// The hand as it is drawn: where it is, and its z axis with its size
	if (Locator::handSystem::has_value())
	{
		const auto hand = Locator::handSystem::value().GetHandMatrix();
		frame.handPosition = glm::vec3(hand[3]);
		frame.handZ = glm::vec3(hand[2]);
	}
	if (Locator::camera::has_value())
	{
		frame.camera = Locator::camera::value().GetDrawnOrigin();
		frame.cameraFocus = Locator::camera::value().GetDrawnFocus();
	}
	if (state.tribalRing.has_value())
	{
		(void)state.tribalRing->Update(frame, seconds);
	}
	std::erase_if(state.tribalColumns, [&frame, seconds](auto& column) { return !column.Update(frame, seconds); });
}

bool LoadBandMesh()
{
	return resources::shared_assets::LoadPowerUpBand("Hand FX") != resources::shared_assets::LoadResult::Failed;
}

/// The hand effect's own id as a sound channel owner: one hand FX
audio::Owner HandFxOwner()
{
	auto& owner = HandMagic().Get<HandFxSoundOwner>();
	if (!owner.id.has_value())
	{
		owner.id = audio::NewObjectId();
	}
	return audio::Owner::Object(*owner.id);
}

/// The band's entity, invisible until it starts
void MakeBandEntity(Band& band)
{
	band.entity = entt::null;
	if (LoadBandMesh() && Locator::entitiesRegistry::has_value())
	{
		auto& registry = Locator::entitiesRegistry::value();
		band.entity = registry.Create();
		registry.Assign<Transform>(band.entity, glm::vec3(0.0f), glm::mat3(1.0f), glm::vec3(1.0f));
		registry.Assign<Mesh>(band.entity, k_BandMesh.value(), static_cast<int8_t>(0), static_cast<int8_t>(0));
		registry.Assign<Alpha>(band.entity, 0.0f);
		// Every draw: the local player's colour (openblack: PLAYER_ONE, inferred) with the band's alpha
		// (components::Alpha, DrawBand); the specular colour is 0 for every band
		const uint32_t rgb = particles::surf_revol::PlayerColour(static_cast<int>(PlayerNames::PLAYER_ONE));
		registry.Assign<ObjectColour>(band.entity, ObjectColour {{static_cast<uint8_t>(argb_colour::Red(rgb)),
		                                                          static_cast<uint8_t>(argb_colour::Green(rgb)),
		                                                          static_cast<uint8_t>(argb_colour::Blue(rgb))}});
		// No projected shadow falls on the band (RenderingSystem's ReceivesDynamicShadow leaves HandFxPart out in
		// local/shaders), and it casts no shadow
		registry.Assign<HandFxPart>(band.entity);
		registry.SetDirty();
	}
}

/// A band, with its entity
Band MakeBand(int index, float start, bool permanent, float duration, uint8_t alpha0, uint8_t alpha1, bool reverse)
{
	Band band {
	    .index = index,
	    .start = start,
	    .duration = duration,
	    .alpha0 = alpha0,
	    .alpha1 = alpha1,
	    .permanent = permanent,
	    .reverse = reverse,
	};
	MakeBandEntity(band);
	return band;
}

void DestroyBand(Band& band)
{
	if (band.entity != entt::null && Locator::entitiesRegistry::has_value())
	{
		auto& registry = Locator::entitiesRegistry::value();
		if (registry.Valid(band.entity))
		{
			registry.Destroy(band.entity);
			registry.SetDirty();
		}
	}
	band.entity = entt::null;
}

/// A permanent band (index = count + 1), at the head
void AddPermanentBand(float start)
{
	auto band = MakeBand(static_cast<int>(Fx().permanent.size()) + 1, start, true, k_BandDuration, k_PermanentAlpha0,
	                     k_PermanentAlpha1, false);
	Fx().permanent.insert(Fx().permanent.begin(), band);
}

/// A temporary band (index = count), at the head
void AddTemporaryBand(float start)
{
	auto band = MakeBand(static_cast<int>(Fx().temporary.size()), start, false, k_BandDuration, k_TemporaryAlpha0,
	                     k_TemporaryAlpha1, false);
	Fx().temporary.insert(Fx().temporary.begin(), band);
}

/// A charge band of charge c: duration lerp(3.5, 1, c), alpha lerp(3, 5, c) -> lerp(15, 50, c)
void AddChargeBand(float charge)
{
	const float duration = hand_bands::ChargeBandSeconds(charge);
	const auto alpha0 = hand_bands::ChargeBandAlpha0(charge);
	const auto alpha1 = hand_bands::ChargeBandAlpha1(charge);
	auto band = MakeBand(static_cast<int>(Fx().temporary.size()), 0.0f, false, duration, alpha0, alpha1, false);
	Fx().temporary.insert(Fx().temporary.begin(), band);
}

/// The hand's root bone in the world
glm::mat4 HandBoneMatrix()
{
	if (!Locator::handSystem::has_value())
	{
		return glm::mat4(1.0f);
	}
	const auto& hand = Locator::handSystem::value();
	// the root bone in the world as the hand finished it
	if (const auto* world = hand.GetWorldBoneMatrices(); world != nullptr && !world->empty())
	{
		return world->front();
	}
	glm::mat4 bone(1.0f);
	if (const auto* bones = hand.GetBoneMatrices(); bones != nullptr && !bones->empty())
	{
		bone = (*bones)[0];
	}
	return hand.GetHandMatrix() * bone;
}

/// The camera's world matrix (inferred) with the band 4 m in front, at half its size. The handedness
/// (right = up x forward) and the column order are also inferred: they decide the side the bands fly from.
glm::mat4 CameraFlyMatrix()
{
	if (!Locator::camera::has_value())
	{
		return glm::mat4(1.0f);
	}
	const auto& camera = Locator::camera::value();
	const auto forward = glm::normalize(camera.GetForward());
	const auto up = glm::normalize(camera.GetUp());
	const auto right = glm::normalize(glm::cross(up, forward));
	glm::mat4 world(glm::vec4(right, 0.0f), glm::vec4(up, 0.0f), glm::vec4(forward, 0.0f),
	                glm::vec4(camera.GetDrawnOrigin(), 1.0f));
	return world * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, k_FlyScale)) *
	       glm::scale(glm::mat4(1.0f), glm::vec3(k_FlyShrink));
}

void SetTransform(entt::entity entity, const glm::mat4& matrix, float alpha)
{
	auto& registry = Locator::entitiesRegistry::value();
	if (entity == entt::null || !registry.Valid(entity))
	{
		return;
	}
	auto& transform = registry.Get<Transform>(entity);
	auto& drawnAlpha = registry.Get<Alpha>(entity);
	const float scale = glm::length(glm::vec3(matrix[0]));
	const glm::vec3 position(matrix[3]);
	const glm::mat3 rotation = scale > 1e-6f ? glm::mat3(matrix) / scale : glm::mat3(1.0f);
	// the band is drawn where and how see-through this sets it: its row is written again when that moved (an idle band
	// is set hidden at the identity every frame)
	if (transform.position != position || transform.scale != glm::vec3(scale) || transform.rotation != rotation ||
	    drawnAlpha.value != alpha)
	{
		transform.position = position;
		transform.scale = glm::vec3(scale);
		transform.rotation = rotation;
		drawnAlpha.value = alpha;
		registry.SetDirty(entity);
	}
}

/// Spins once grown, flies from the camera (the fly matrix) onto the hand's root bone
/// (a permanent band lerps the matrices, a temporary one slerps), alpha lerp(alpha0, alpha1, f)
void DrawBand(Band& band, float dt, const glm::mat4& bone, const glm::mat4& fly)
{
	band.time += dt;
	const float t = band.time - band.start;
	if (t <= 0.0f)
	{
		SetTransform(band.entity, glm::mat4(1.0f), 0.0f);
		return;
	}
	band.angle = hand_bands::NextSpinAngle(band.angle, band.index, dt);
	float f = t / band.duration;
	if (f > 1.0f)
	{
		band.done = true;
	}
	if (band.reverse)
	{
		f = 1.0f - f;
	}
	f = std::clamp(f, 0.0f, 1.0f);
	const float alpha =
	    (static_cast<float>(band.alpha0) + (static_cast<float>(band.alpha1) - static_cast<float>(band.alpha0)) * f) / 255.0f;
	// The local matrix is 10 I with the translation (0, 0, 10 + 40 index): the band sits on the root bone's own Z
	// axis (the forearm), like a bracelet. Once it has arrived (f >= 1) every row's (x, y) turns by the angle about
	// that Z ((x, y) -> (c x + s y, c y - s x), c rounded to a float; the translation's (x, y) stays 0) =
	// TurnRows(2). Then local * bone (rows) = bone * local
	glm::mat3 rows(k_BandScale);
	if (f >= 1.0f)
	{
		const auto c = static_cast<double>(static_cast<float>(std::cos(static_cast<double>(band.angle))));
		affine::TurnRows(rows, 2, c, std::sin(static_cast<double>(band.angle)));
	}
	glm::mat4 local(rows);
	local[3] = glm::vec4(0.0f, 0.0f, hand_bands::HeightAlongArm(band.index), 1.0f);
	const glm::mat4 onHand = bone * local;
	if (f >= 1.0f)
	{
		SetTransform(band.entity, onHand, alpha);
		return;
	}
	glm::mat4 result;
	if (band.permanent)
	{
		result = fly + (onHand - fly) * f;
	}
	else
	{
		// The rotations slerped, the translations and the scales lerped
		const float s0 = glm::length(glm::vec3(fly[0]));
		const float s1 = glm::length(glm::vec3(onHand[0]));
		const auto q0 = glm::quat_cast(glm::mat3(fly) / std::max(s0, 1e-6f));
		const auto q1 = glm::quat_cast(glm::mat3(onHand) / std::max(s1, 1e-6f));
		const auto rotation = glm::mat4_cast(glm::slerp(q0, q1, f));
		const glm::vec3 position = glm::mix(glm::vec3(fly[3]), glm::vec3(onHand[3]), f);
		result =
		    glm::translate(glm::mat4(1.0f), position) * rotation * glm::scale(glm::mat4(1.0f), glm::vec3(s0 + (s1 - s0) * f));
	}
	SetTransform(band.entity, result, alpha);
}

const ecs::components::SpellSeed* InHandSeed()
{
	if (Fx().inHandSeed == entt::null || !Locator::entitiesRegistry::has_value())
	{
		return nullptr;
	}
	auto& registry = Locator::entitiesRegistry::value();
	return ecs::IsAvailable(Fx().inHandSeed) ? registry.TryGet<const ecs::components::SpellSeed>(Fx().inHandSeed) : nullptr;
}
} // namespace

void hand_fx::RemoveAllPermanentBands()
{
	for (auto& band : Fx().permanent)
	{
		DestroyBand(band);
	}
	Fx().permanent.clear();
}

void hand_fx::RemoveHandSpellVisuals()
{
	// LH_SAMPLE_G_SHAKEHAND_01 from the InGame bank, owned by the hand effect, not 3D; then one temporary band
	// going back: alpha 5 -> 50 reversed, 1 s
	{
		audio::PlayOptions options;
		options.sample = {audio::Bank(audio::SfxBank::InGame), 0x77};
		options.owner = HandFxOwner();
		options.is3D = false;
		audio::PlaySoundEffect(options);
	}
	auto band = MakeBand(static_cast<int>(Fx().temporary.size()), 0.0f, false, hand_bands::k_ShakeOffSeconds,
	                     hand_bands::k_ShakeOffAlpha0, hand_bands::k_ShakeOffAlpha1, true);
	Fx().temporary.insert(Fx().temporary.begin(), band);
}

void hand_fx::AddSpellToHandVisuals(bool delayed)
{
	for (int i = 1; i <= hand_bands::k_FlyInBands; ++i)
	{
		AddTemporaryBand(hand_bands::FlyInStart(i, delayed));
	}
	// G_SpellPowerUpBand: no owner, mode 3, no loops, not 3D, InGame bank
	audio::PlaySoundEffect(audio::Owner::None(), 0x23, 3, 0, false, false, audio::SfxBank::InGame);
}

void hand_fx::SetPowerUpLevel(int level, bool delayed)
{
	const int difference = level - PowerUpLevel();
	if (difference > 0)
	{
		for (int i = 0; i < difference && PowerUpLevel() != k_MaxPermanentBands; ++i)
		{
			AddPermanentBand(hand_bands::PermanentStart(delayed));
		}
	}
	else
	{
		for (int i = 0; i < -difference && !Fx().permanent.empty(); ++i)
		{
			// The newest one goes
			DestroyBand(Fx().permanent.front());
			Fx().permanent.erase(Fx().permanent.begin());
		}
	}
}

int hand_fx::PowerUpLevel()
{
	return static_cast<int>(Fx().permanent.size());
}

void hand_fx::StartTribalPowerRing(int tribe)
{
	StopTribalPowerRing();
	// It starts at the camera and flies in to the hand
	const auto start = Locator::camera::has_value() ? Locator::camera::value().GetDrawnOrigin() : glm::vec3(0.0f);
	Fx().tribalRing.emplace(TribalPowerName(tribe), start, TribalPowerColour(PlayerNames::PLAYER_ONE), true);
}

void hand_fx::StopTribalPowerRing()
{
	Fx().tribalRing.reset();
}

void hand_fx::ReleaseOrCreateTribalPowerRing(int tribe, const glm::vec3& handPosition)
{
	auto& s = Fx();
	if (s.tribalRing.has_value())
	{
		s.tribalRing->Release(handPosition);
		s.tribalColumns.push_back(*s.tribalRing);
		s.tribalRing.reset();
		return;
	}
	CreateTribalPowerColumn(tribe, handPosition, PlayerNames::PLAYER_ONE);
}

void hand_fx::CreateTribalPowerColumn(int tribe, const glm::vec3& position, PlayerNames player)
{
	Fx().tribalColumns.emplace_back(TribalPowerName(tribe), position, TribalPowerColour(player), false);
}

void hand_fx::SetInterface(const gui::GameInterface* interface)
{
	if (Locator::magicSystem::has_value())
	{
		Locator::magicSystem::value().HandMagic().Get<HandFxText>().interface = interface;
	}
}

std::vector<const tribal_spin::Runner*> hand_fx::GetTribalPowerRunners()
{
	std::vector<const tribal_spin::Runner*> runners;
	if (!Locator::magicSystem::has_value())
	{
		return runners;
	}
	const auto& s = Fx();
	if (s.tribalRing.has_value())
	{
		runners.push_back(&*s.tribalRing);
	}
	for (const auto& column : s.tribalColumns)
	{
		runners.push_back(&column);
	}
	return runners;
}

std::vector<OrientedTextVertex> hand_fx::GetTribalPowerText(const tribal_spin::Runner& runner)
{
	std::vector<OrientedTextVertex> vertices;
	const auto* interface = TextInterface();
	if (interface == nullptr)
	{
		return vertices;
	}
	const auto& font = interface->GetFont();
	const auto colour = runner.Colour();
	for (const auto& letter : runner.GetSpin().Letters())
	{
		const TextFrame frame {.origin = letter.origin, .axes = letter.axes};
		AppendOrientedText(vertices, font, frame, 0, letter.down, std::u16string_view(&letter.character, 1), glm::vec3(0.0f),
		                   letter.size, 1.0f, {colour.r, colour.g, colour.b, letter.alpha});
	}
	return vertices;
}

const graphics::Texture2D* hand_fx::GetTribalPowerTexture()
{
	const auto* interface = TextInterface();
	return interface != nullptr ? &interface->GetFontTexture() : nullptr;
}

void hand_fx::Update(float seconds)
{
	auto& s = Fx();
	auto& registry = Locator::entitiesRegistry::value();
	// the glow: an object of the magic or the magic living kind, or a spell seed, in the hand
	s.glowAlpha = 0.0f;
	if (Locator::handSystem::has_value())
	{
		if (const auto held = Locator::handSystem::value().GetHeldObject(); held && ecs::IsAvailable(*held))
		{
			const auto* info =
			    Locator::dynamicsSystem::has_value() ? Locator::dynamicsSystem::value().ObjectInfo(*held) : nullptr;
			if (GlowsInHand(info != nullptr ? std::optional(info->type) : std::nullopt,
			                registry.AllOf<ecs::components::SpellSeed>(*held)))
			{
				s.glowAlpha = k_GlowAlpha;
			}
		}
	}
	// the charge bands while one of the player's icons charges for this hand
	s.wasCharging = s.charging;
	const auto* icons = gestures::GetIconProvider();
	s.charging = icons != nullptr && icons->AnyIconChargingForHand();
	const bool started = !s.wasCharging && s.charging;
	// (StopImmersion(10) on the way out, StartImmersion(10) while charging: force feedback, not ported)
	if (s.charging)
	{
		s.chargeTimer += seconds;
		const float charge = std::clamp(icons->MaxChargeFraction(), 0.0f, 1.0f); // clamped
		if (hand_bands::ChargeBandDue(started, s.chargeTimer, charge))
		{
			s.chargeTimer = 0.0f;
			AddChargeBand(charge);
		}
	}
	// the flowing texture's frame: += dt x -20 in [0, 64), the cell (frame % 32) of an 8 x 4 atlas; the frame is
	// rounded to the nearest, not truncated (frame_anim::HandFlowFrame)
	if (s.glowAlpha > 0.01f)
	{
		s.glowUv = graphics::frame_anim::HandFlowFrame(s.glowFrame, seconds, k_GlowRate, k_GlowFrames);
	}
	// the bands on the hand's root bone: the permanent ones, then the temporary ones (a finished one goes)
	const auto bone = HandBoneMatrix();
	const auto fly = CameraFlyMatrix();
	for (auto& band : s.permanent)
	{
		DrawBand(band, seconds, bone, fly);
	}
	for (auto it = s.temporary.begin(); it != s.temporary.end();)
	{
		if (it->done)
		{
			DestroyBand(*it);
			it = s.temporary.erase(it);
			continue;
		}
		DrawBand(*it, seconds, bone, fly);
		++it;
	}
}

void hand_fx::UpdateTribalPower(float seconds)
{
	StepTribalPower(Fx(), seconds);
}

hand_fx::Glow hand_fx::GetGlow()
{
	return {Fx().glowAlpha, Fx().glowUv};
}

void hand_fx::CreateInHandEffect(entt::entity seed)
{
	ReleaseInHandEffect();
	auto& registry = Locator::entitiesRegistry::value();
	if (!ecs::IsAvailable(seed) || !registry.AllOf<ecs::components::SpellSeed>(seed))
	{
		return;
	}
	const auto& component = registry.Get<const ecs::components::SpellSeed>(seed);
	const auto& info = seed::InfoOf(component);
	// the power-up level's particleTypeInHand
	const auto type = MagicInfoForPowerUpLevel(Locator::infoConstants::value(), info, component.powerUp).particleTypeInHand;
	Fx().inHandSeed = seed;
	Fx().inHandAtBone = info.attachInHandEffectToBone == 1; // every seed but water's
	const auto file = particles::ParticleTypeFile(type);
	if (file.empty())
	{
		return;
	}
	Fx().inHandType = type;
	glm::vec3 handPos(0.0f);
	if (Locator::handSystem::has_value())
	{
		handPos = glm::vec3(Locator::handSystem::value().GetHandMatrix()[3]);
	}
	// at the hand's origin, with the seed's player; stepped by the hand
	Fx().inHandEffect = Locator::particleSystem::value().StartForSpell(file, handPos, glm::vec3(0.0f), 1.0f, nullptr, false);
	particles::manager::SetPerFrame(Fx().inHandEffect);
	// drawn at once inside the hand's Z-sorted object
	Locator::particleSystem::value().SetDrawPath(Fx().inHandEffect, particles::manager::DrawPath::Immediate);
	if (auto* effect = Locator::particleSystem::value().Find(Fx().inHandEffect); effect != nullptr)
	{
		effect->SetPlayer(static_cast<int>(component.creator.player));
	}
}

void hand_fx::ReleaseInHandEffect()
{
	if (Fx().inHandEffect != 0)
	{
		Locator::particleSystem::value().Delete(Fx().inHandEffect);
	}
	Fx().inHandEffect = 0;
	Fx().inHandSeed = entt::null;
}

std::optional<entt::entity> hand_fx::InHandEffectSeed()
{
	const auto seed = Fx().inHandSeed;
	if (Fx().inHandEffect == 0 || seed == entt::null || !Locator::entitiesRegistry::has_value() ||
	    !Locator::entitiesRegistry::value().Valid(seed) || !ecs::IsAvailable(seed))
	{
		return std::nullopt;
	}
	return seed;
}

std::optional<bool> hand_fx::InHandEffectAtBone()
{
	return Fx().inHandEffect != 0 ? std::optional(Fx().inHandAtBone) : std::nullopt;
}

std::optional<glm::vec3> hand_fx::InHandEffectPlace()
{
	return Fx().inHandEffect != 0 ? std::optional(Fx().inHandPoint) : std::nullopt;
}

std::optional<hand_fx::InHandEffectFile> hand_fx::InHandEffectOf()
{
	// none in a world with no miracles' service, which keeps the hand's effects
	if (!Locator::magicSystem::has_value() || Fx().inHandEffect == 0 || !Locator::particleSystem::has_value() ||
	    Locator::particleSystem::value().Find(Fx().inHandEffect) == nullptr)
	{
		return std::nullopt;
	}
	return InHandEffectFile {.effect = Fx().inHandEffect, .type = Fx().inHandType};
}

uint32_t hand_fx::RestoreInHandEffect(std::unique_ptr<particles::Effect> effect, entt::entity seed, ParticleType type,
                                      bool atBone)
{
	ReleaseInHandEffect();
	if (effect == nullptr)
	{
		return 0;
	}
	Fx().inHandSeed = seed;
	Fx().inHandAtBone = atBone;
	Fx().inHandType = type;
	// taken in as saved, nothing started again: stepped by the hand and drawn at once inside the hand's Z-sorted
	// object, as one the seed made
	Fx().inHandEffect = particles::manager::AdoptForSpell(std::move(effect), nullptr);
	particles::manager::SetPerFrame(Fx().inHandEffect);
	Locator::particleSystem::value().SetDrawPath(Fx().inHandEffect, particles::manager::DrawPath::Immediate);
	return Fx().inHandEffect;
}

void hand_fx::UpdateInHandEffect(float milliseconds)
{
	auto& s = Fx();
	if (s.inHandEffect == 0)
	{
		return;
	}
	const auto* seed = InHandSeed();
	auto* effect = Locator::particleSystem::value().Find(s.inHandEffect);
	if (effect == nullptr || !Locator::handSystem::has_value())
	{
		s.inHandEffect = 0;
		return;
	}
	const auto& hand = Locator::handSystem::value();
	particles::ProcessInfo info;
	// at the hand's place, or for a seed drawn at the bone the mean place of the ends of the hand's drawn bones
	std::span<const uint32_t> parents;
	if (s.inHandAtBone && Locator::resources::has_value() &&
	    Locator::resources::value().GetMeshes().Contains(ecs::components::Hand::k_MeshId))
	{
		parents = Locator::resources::value().GetMeshes().Handle(ecs::components::Hand::k_MeshId)->GetBoneParents();
	}
	const auto* world = hand.GetWorldBoneMatrices();
	info.handPos = InHandEffectPoint(s.inHandAtBone, glm::vec3(hand.GetHandMatrix()[3]), parents,
	                                 world != nullptr ? std::span<const glm::mat4>(*world) : std::span<const glm::mat4>());
	s.inHandPoint = info.handPos;
	info.interfacePos = info.handPos;
	info.power = seed != nullptr ? seed->power : 1.0f; // the seed's PSys power
	info.enabled = true;
	effect->SetMagnitude(hand.GetHandScale());
	// a step of max(1, the game time step) ms; drawn only once the seed is ready (in the hand pass)
	if (seed != nullptr && !seed->ready)
	{
		return; // (inferred) not stepped either until it is drawn
	}
	if (!Locator::particleSystem::value().ProcessForSpell(s.inHandEffect, info, std::max(1.0f, milliseconds) * 0.001f))
	{
		s.inHandEffect = 0; // finished
	}
}

glm::vec3 hand_fx::InHandEffectPoint(bool atBone, glm::vec3 handPos, std::span<const uint32_t> parents,
                                     std::span<const glm::mat4> worldBones)
{
	if (!atBone)
	{
		return handPos;
	}
	return creature_turn_pose::LeafMean(parents, worldBones, 0).value_or(handPos);
}

void hand_fx::Reset()
{
	RemoveAllPermanentBands();
	for (auto& band : Fx().temporary)
	{
		DestroyBand(band);
	}
	Fx() = HandFxState {};
}

void hand_fx::OnClearMap()
{
	ReleaseInHandEffect();
	// every tribe's name goes with the land: the ring round the hand and the columns still rising from a cast
	Fx().tribalRing.reset();
	Fx().tribalColumns.clear();
}

void hand_fx::OnNewLand()
{
	// the last land's entities went with its registry; their ids may be given out again, so none is destroyed
	for (auto& band : Fx().permanent)
	{
		MakeBandEntity(band);
	}
	for (auto& band : Fx().temporary)
	{
		MakeBandEntity(band);
	}
}
