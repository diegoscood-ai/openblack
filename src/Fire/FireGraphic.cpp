/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "FireGraphic.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include <algorithm>
#include <array>
#include <list>
#include <memory>
#include <optional>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

#include <spdlog/spdlog.h>

#include "3D/FrameAnim.h"
#include "3D/L3DMesh.h"
#include "3D/L3DSubMesh.h"
#include "3D/LandIslandInterface.h"
#include "3D/LandLight.h"
#include "3D/LandMorph.h"
#include "Audio/Audio.h"
#include "Common/GameRandom.h"
#include "Creature/CreatureRig.h"
#include "Debug/TraceLog.h"
#include "ECS/Animations.h"
#include "ECS/Components/AnimatedStatic.h"
#include "ECS/Components/Creature.h"
#include "ECS/Components/CreatureBody.h"
#include "ECS/Components/Fragment.h"
#include "ECS/Components/MagicFireBall.h"
#include "ECS/Components/Mesh.h"
#include "ECS/Components/MorphWithTerrain.h"
#include "ECS/Components/SkeletalAnimation.h"
#include "ECS/Components/Transform.h"
#include "ECS/Components/Tree.h"
#include "ECS/Fire/FireEffect.h"
#include "ECS/Fire/FireGraphicData.h"
#include "ECS/Fire/FireObjectTraits.h"
#include "ECS/Life.h"
#include "ECS/MapCells.h"
#include "ECS/MobileDrawing.h"
#include "ECS/Registry.h"
#include "ECS/Systems/FireSystemInterface.h"
#include "ECS/Trees.h"
#include "ECS/Weather/Weather.h"
#include "GameClock.h"
#include "Graphics/ArgbColour.h"
#include "Graphics/ObjectListFrame.h"
#include "Graphics/ZSort.h"
#include "Locator.h"
#include "Particles/Noise.h"
#include "Particles/ParticleManager.h"
#include "Physics/DamageMesh.h"
#include "Resources/ResourcesInterface.h"

using namespace openblack;
using namespace openblack::ecs;
using namespace openblack::ecs::fire;

namespace
{
constexpr float k_FlameLife = 4.3f;
constexpr float k_FlameFadeIn = 1.0f;
constexpr float k_PuffLife = 3.0f;
constexpr uint32_t k_BurstTurns = 30;
constexpr float k_PuffsPerSecond = 4.0f;

using graphic::Graphic;
using graphic::SpritePos;

/// The game's fire graphics; stops with a message when there are none (before the game or after it has gone)
systems::FireSystemInterface& Graphics()
{
	if (!Locator::fireSystem::has_value())
	{
		std::fputs("ecs::fire::graphic: no fire graphics in the locator (Locator::fireSystem)\n", stderr);
		std::abort();
	}
	return Locator::fireSystem::value();
}

/// The local random generator (the local seed)
using game_random::LocalFloatRand;
using game_random::LocalRand;

particles::Creator MakeCreator(const char* texture, bool additive, float originY, float stretch)
{
	particles::Creator creator;
	creator.kind = particles::Creator::Kind::Sprite;
	creator.className = "FireGraphic";
	creator.texture = texture;
	// The frame is the cell (the sprite flags' low 6 bits), 8 cells a row; (inferred) that S_Fire is drawn 8 x 8 like
	// S_SpriteSheet3. The flame cells (fmod(.., 32) + 32, frame_anim::FireCell) need 64 frames: ParticleFrameIndex then
	// keeps them as they are
	creator.spritesPerRow = 8;
	creator.numFrames = 64;
	creator.additive = additive;
	creator.originY = originY;
	creator.stretch = stretch;
	return creator;
}

/// The materials S_Fire (mode 13), S_SpriteSheet3 (13) and S_SpriteSheet3 (6); the shared sprite has size 1 and height
/// 2. Each flame sets the sprite's x origin to 0 and its y origin to height x size x -1 = -2 x size: the sprite draw
/// subtracts it, so the flame's local y runs from 0 to 4 x size on the screen's up and its base stays on the point. As a
/// PSys creator that is SpriteOriginY = -1 (oy = OriginY x size x stretch).
const particles::Creator& FlameCreator()
{
	static const auto creator = MakeCreator("S_Fire", true, -1.0f, 2.0f);
	return creator;
}
/// The steam and smoke: their draws never set the shared sprite's origin, so each atom carries the origin the last flame
/// drawn left (graphic::CarrySpriteOrigin); the creator's origin is not used
const particles::Creator& SteamCreator()
{
	static const auto creator = MakeCreator("S_SpriteSheet3", true, 0.0f, 2.0f);
	return creator;
}
const particles::Creator& SmokeCreator()
{
	static const auto creator = MakeCreator("S_SpriteSheet3", false, 0.0f, 2.0f);
	return creator;
}

const graphics::L3DMesh* MeshOf(entt::entity object)
{
	auto& registry = Locator::entitiesRegistry::value();
	const auto* mesh = registry.TryGet<const components::Mesh>(object);
	if (mesh == nullptr || !Locator::resources::has_value())
	{
		return nullptr;
	}
	auto& meshes = Locator::resources::value().GetMeshes();
	if (!meshes.Contains(mesh->id))
	{
		return nullptr;
	}
	return &*meshes.Handle(mesh->id);
}

/// A random point of a random triangle of the mesh (the plain object path), in the mesh's own coordinates; trees x 0.5.
/// False without a mesh. The triangle is drawn from all the drawable ones, then two fractions of its edges from its first
/// corner, folded back into it when they add up to more than 1 (the box-centre fallback for a mesh with none is ours)
/// The bones of an animated body as posed this turn, in the space it is drawn in, and the matrix that places them in the
/// world: a creature's, a villager's or an animal's, an animated static's; none for anything else or a body with no pose
struct PosedBones
{
	std::span<const glm::mat4> bones;
	glm::mat4 placement {1.0f};
};
std::optional<PosedBones> PosedBodyOf(entt::entity object)
{
	const auto& registry = std::as_const(Locator::entitiesRegistry::value());
	if (!registry.AllOf<components::Transform>(object))
	{
		return std::nullopt;
	}
	if (const auto* body = registry.TryGet<const components::CreatureAnimation>(object);
	    body != nullptr && registry.AllOf<components::Creature>(object) && !body->boneMatrices.empty())
	{
		const auto& at = registry.Get<const components::Transform>(object);
		return PosedBones {.bones = body->boneMatrices,
		                   .placement = creature::PlacementMatrix(at.position, at.rotation, at.scale)};
	}
	if (const auto* animation = registry.TryGet<const components::SkeletalAnimation>(object))
	{
		const auto& pose = DrawnPose(*animation);
		if (!pose.empty())
		{
			return PosedBones {.bones = pose, .placement = DrawnModel(registry, object)};
		}
	}
	if (const auto* still = registry.TryGet<const components::AnimatedStaticPose>(object);
	    still != nullptr && !still->bones.empty())
	{
		return PosedBones {.bones = still->bones, .placement = DrawnModel(registry, object)};
	}
	return std::nullopt;
}

bool LocalRandomFlamePosition(entt::entity object, glm::vec3& position, int& index)
{
	// An animated body burns at one of its bones, drawn at as the bone is posed (WorldFlamePosition)
	if (const auto body = PosedBodyOf(object))
	{
		index = static_cast<int>(LocalRand(graphic::FlameBoneRange(body->bones.size())));
		position = glm::vec3(body->bones[static_cast<size_t>(index)][3]);
		return true;
	}
	// A building with a damage mesh burns at a random point of that mesh's surface, taken into the building's own space
	// through its drawn matrix (index 0); a building with none, or none found, as any other object
	const auto& entities = std::as_const(Locator::entitiesRegistry::value());
	if (const auto* damage = entities.TryGet<const components::BuildingDamage>(object);
	    damage != nullptr && damage->mesh != nullptr && entities.AllOf<components::Transform>(object))
	{
		if (const auto point = graphic::DamageMeshFlamePoint(*damage->mesh, DrawnModel(entities, object),
		                                                     [](float x) { return LocalFloatRand(x); }))
		{
			position = *point;
			index = 0;
			return true;
		}
	}
	const auto* mesh = MeshOf(object);
	if (mesh == nullptr)
	{
		position = glm::vec3(0.0f);
		return false;
	}
	// The drawable triangles, part by part: those of the parts of the top detail that show with no status, as the
	// original's count reads what the last draw left (the top detail, status 0 for all but a graveyard)
	std::vector<std::array<glm::vec3, 3>> triangles;
	for (const auto& subMesh : mesh->GetSubMeshes())
	{
		if ((subMesh->GetFlags().lodMask & 1) == 0 || subMesh->GetFlags().status != 0)
		{
			continue;
		}
		const auto& p = subMesh->GetCollisionPositions();
		const auto& indices = subMesh->GetCollisionIndices();
		for (size_t i = 0; i + 2 < indices.size(); i += 3)
		{
			if (indices[i] < p.size() && indices[i + 1] < p.size() && indices[i + 2] < p.size())
			{
				triangles.push_back({p[indices[i]], p[indices[i + 1]], p[indices[i + 2]]});
			}
		}
	}
	if (triangles.empty())
	{
		position = mesh->GetBoundingBox().Center();
		index = 0;
	}
	else
	{
		index = static_cast<int>(LocalRand(static_cast<int32_t>(triangles.size())));
		const float a = LocalFloatRand(1.0f);
		const float b = LocalFloatRand(1.0f);
		position = graphic::TrianglePoint(triangles[static_cast<size_t>(index)], a, b);
	}
	auto& registry = Locator::entitiesRegistry::value();
	if (registry.AnyOf<components::Tree, components::DeadTree>(object))
	{
		position *= 0.5f; // any kind of tree
	}
	return true;
}

/// The object's matrix x the local point; for an animated body, where its flame's bone is posed this turn
glm::vec3 WorldFlamePosition(entt::entity object, const glm::vec3& local, int index)
{
	if (const auto body = PosedBodyOf(object);
	    body.has_value() && index >= 0 && static_cast<size_t>(index) < body->bones.size())
	{
		return glm::vec3(creature::PosedBone(static_cast<uint32_t>(index), body->bones, body->placement)[3]);
	}
	// The matrix is the object's drawn one: where it is drawn
	const auto& registry = Locator::entitiesRegistry::value();
	if (!registry.AllOf<components::Transform>(object))
	{
		return local;
	}
	return glm::vec3(DrawnModel(registry, object) * glm::vec4(local, 1.0f));
}

/// Where the burning object is drawn (its drawn matrix's translation): the flames, the steam, the smoke and the light
glm::vec3 DrawnObjectPosition(entt::entity object)
{
	const auto& registry = Locator::entitiesRegistry::value();
	return registry.AllOf<components::Transform>(object) ? DrawnPosition(registry, object) : glm::vec3(0.0f);
}

/// The flames
void UpdateFlames(Graphic& graphic, const FireEffect& fire, float dt)
{
	const float fraction = fire.FireFraction();
	graphic::AccumulateFlames(graphic.flameAccumulator, graphic.veryHotDone, graphic.maxFlames, fraction, dt,
	                          (fire.flags & FireEffect::k_VeryHot) != 0, (fire.flags & FireEffect::k_JustIgnited) != 0);
	while (static_cast<float>(graphic.flameCount) < graphic.flameAccumulator)
	{
		++graphic.flameCount;
		SpritePos flame;
		if (LocalRandomFlamePosition(graphic.object, flame.position, flame.index))
		{
			graphic.flames.push_front(flame);
		}
	}
	for (auto it = graphic.flames.begin(); it != graphic.flames.end();)
	{
		it->age += dt;
		const auto alpha = graphic::FlameAlpha(it->age);
		if (!alpha.has_value())
		{
			it = graphic.flames.erase(it);
			continue;
		}
		it->scale = (fraction + 1.0f) * 0.5f * graphic.localScale;
		it->alpha = *alpha;
		++it;
	}
}

/// The puffs of the steam and the smoke at the object, with the smoothed wind there (ECS/Weather)
void UpdatePuffs(std::list<SpritePos>& puffs, float dt, float alpha0, float rise, const glm::vec3& at)
{
	graphic::StepPuffs(puffs, dt, alpha0, rise, weather::GetWindAt(at, true));
}
} // namespace

void graphic::AccumulateFlames(float& accumulator, bool& veryHotDone, int maxFlames, float fraction, float dt, bool veryHot,
                               bool justIgnited)
{
	if (fraction == 0.0f)
	{
		return;
	}
	const auto maximum = static_cast<float>(maxFlames);
	accumulator += maximum / k_FlameLife * fraction * dt;
	if (veryHot && !veryHotDone)
	{
		veryHotDone = true;
		accumulator += maximum;
	}
	if (justIgnited)
	{
		accumulator += static_cast<float>((maxFlames + 1) / 2);
	}
}

int graphic::MaxFlames(bool anyTree, float radius2D, float height)
{
	const float largest = radius2D > height ? radius2D : height;
	// a size that compares with nothing counts as under 3
	return anyTree ? 2 : (!(largest >= 3.0f) ? 2 : 7);
}

std::optional<glm::vec3> graphic::DamageMeshFlamePoint(const openblack::physics::damage::Mesh& mesh, const glm::mat4& drawn,
                                                       const std::function<float(float)>& rand)
{
	const auto point = mesh.RandomSurfacePoint(rand);
	if (!point)
	{
		return std::nullopt;
	}
	return glm::vec3(glm::inverse(drawn) * glm::vec4(*point, 1.0f));
}

glm::vec3 graphic::TrianglePoint(const std::array<glm::vec3, 3>& corners, float a, float b)
{
	if (static_cast<double>(a) + static_cast<double>(b) > 1.0)
	{
		a = 1.0f - a;
		b = 1.0f - b;
	}
	return corners[0] + (corners[1] - corners[0]) * a + (corners[2] - corners[0]) * b;
}

float graphic::LocalFlameScale(bool anyTree, bool complexOrCitadelPart, float height)
{
	if (anyTree)
	{
		return height * 0.2f;
	}
	return height * (complexOrCitadelPart ? 0.3f : 0.5f);
}

glm::vec3 graphic::SizzlePoint(entt::entity object)
{
	return DrawnObjectPosition(object);
}

float graphic::ObjectFlameScale(entt::entity object)
{
	const auto& registry = Locator::entitiesRegistry::value();
	const bool tree = registry.AnyOf<components::Tree, components::DeadTree>(object);
	// the creature's body (the one complex model) and the citadel's parts (an info type of citadel: the temple, worship
	// sites and their altars, spell icons)
	const bool complexOrCitadelPart =
	    registry.AllOf<components::Creature>(object) || map_cells::TypeOf(object) == ObjectType::Citadel;
	return LocalFlameScale(tree, complexOrCitadelPart, traits::Height(object));
}

std::optional<uint8_t> graphic::FlameAlpha(float age)
{
	if (age > k_FlameLife)
	{
		return std::nullopt;
	}
	const float fadeOut = 1.0f / (k_FlameLife - k_FlameFadeIn);
	// an age that compares with nothing is still fading in, and an alpha that compares with nothing is 0
	float alpha = !(age >= k_FlameFadeIn) ? (1.0f / k_FlameFadeIn) * age : 1.0f - (age - k_FlameFadeIn) * fadeOut;
	alpha = !(alpha > 0.0f) ? 0.0f : (alpha < 1.0f ? alpha : 1.0f);
	alpha *= 250.0f;
	alpha = !(alpha > 0.0f) ? 0.0f : (alpha < 255.0f ? alpha : 255.0f);
	return static_cast<uint8_t>(alpha);
}

bool graphic::StartsSteam(uint8_t fireFlags, float temperature, float lastSteamTemperature)
{
	return (fireFlags & FireEffect::k_Cooling) != 0 && temperature > 75.0f && temperature > lastSteamTemperature;
}

bool graphic::BurstOver(uint32_t start, uint32_t turn)
{
	return turn > start + k_BurstTurns;
}

int graphic::PuffsDue(float& accumulator, int& count, float dt)
{
	accumulator += k_PuffsPerSecond * dt;
	int due = 0;
	while (static_cast<float>(count) < accumulator)
	{
		++count;
		++due;
	}
	return due;
}

audio::PlayOptions graphic::SizzleOptions(uint32_t owner, const glm::vec3& at)
{
	audio::PlayOptions options;
	options.sample = {audio::Bank(audio::SfxBank::InGame), 0x35};
	options.owner = audio::Owner::Object(owner);
	options.is3D = true;
	options.track = false;
	options.position = at;
	return options;
}

void graphic::StepPuffs(std::list<SpritePos>& puffs, float dt, float alpha0, float rise, const glm::vec3& wind)
{
	const float inverseLife = 1.0f / k_PuffLife;
	for (auto it = puffs.begin(); it != puffs.end();)
	{
		it->age += dt;
		if (it->age > k_PuffLife)
		{
			it = puffs.erase(it);
			continue;
		}
		const float t = inverseLife * it->age;
		// From 0.2 to 2.6 of the base scale, for steam and smoke alike
		it->scale = ((2.6f - 0.2f) * t + 0.2f) * it->baseScale;
		it->alpha = static_cast<uint8_t>(std::lrint((0.0f - alpha0) * t + alpha0)); // rounded to nearest
		// Eases towards half the wind at 0.1 a second
		const glm::vec3 pull = (wind * 0.5f - it->velocity) * 0.1f * dt;
		it->velocity += pull;
		it->velocity.y += rise * dt;
		it->position += it->velocity * (dt * it->baseScale);
		++it;
	}
}

namespace
{

SpritePos NewPuff(const Graphic& graphic, const glm::vec3& world, int index)
{
	SpritePos puff {
	    .position = world,
	    .index = index,
	    .baseScale = graphic.scaleMultiplier * graphic.localScale,
	};
	const float x = LocalFloatRand(2.0f) - 1.0f;
	const float z = LocalFloatRand(2.0f) - 1.0f;
	puff.velocity = glm::vec3(x * 1.0f, 0.0f, z * 1.0f);
	return puff;
}

void UpdateSteam(Graphic& graphic, const FireEffect& fire, float dt)
{
	if (graphic.steamStart == 0)
	{
		if (graphic::StartsSteam(fire.flags, fire.temperature, graphic.steamTemperature))
		{
			graphic.steamStart = game_clock::Turn();
			graphic.steamCount = 0;
			graphic.steamAccumulator = 0.0f;
			graphic.steamTemperature = fire.temperature;
			// The sizzle: InGame sample 0x35 (G_Steam_01), owned by the fire graphic, 3D, track 0, where the burning
			// object is drawn, as the steam's puffs
			if (graphic.soundOwner == 0)
			{
				graphic.soundOwner = audio::NewObjectId();
			}
			audio::PlaySoundEffect(graphic::SizzleOptions(graphic.soundOwner, graphic::SizzlePoint(graphic.object)));
		}
	}
	else if (graphic::BurstOver(graphic.steamStart, game_clock::Turn()))
	{
		graphic.steamStart = 0;
	}
	else
	{
		for (int due = graphic::PuffsDue(graphic.steamAccumulator, graphic.steamCount, dt); due > 0; --due)
		{
			glm::vec3 local;
			int index = 0;
			if (LocalRandomFlamePosition(graphic.object, local, index))
			{
				graphic.steam.push_front(NewPuff(graphic, WorldFlamePosition(graphic.object, local, index), index));
			}
		}
	}
	UpdatePuffs(graphic.steam, dt, 100.0f, 1.0f, DrawnObjectPosition(graphic.object));
}

void UpdateSmoke(Graphic& graphic, const FireEffect& fire, float dt)
{
	if (graphic.smokeStart == 0)
	{
		if ((fire.flags & FireEffect::k_JustExtinguished) != 0)
		{
			graphic.smokeStart = game_clock::Turn();
			graphic.smokeCount = 0;
			graphic.smokeAccumulator = 0.0f;
			LocalRandomFlamePosition(graphic.object, graphic.smokeLocal, graphic.smokeIndex);
		}
	}
	else if (graphic::BurstOver(graphic.smokeStart, game_clock::Turn()))
	{
		graphic.smokeStart = 0;
	}
	else
	{
		for (int due = graphic::PuffsDue(graphic.smokeAccumulator, graphic.smokeCount, dt); due > 0; --due)
		{
			graphic.smoke.push_front(NewPuff(
			    graphic, WorldFlamePosition(graphic.object, graphic.smokeLocal, graphic.smokeIndex), graphic.smokeIndex));
		}
	}
	UpdatePuffs(graphic.smoke, dt, 180.0f, 2.0f, DrawnObjectPosition(graphic.object));
}

/// One step of a fire's graphic by the frame's `seconds`, with the catch-up of one long not stepped
/// (graphic::StepSeconds): its flames, steam and smoke by its flags, then its light map's stamp into the land's light
void StepGraphic(uint32_t id, Graphic& graphic, float seconds)
{
	const auto* fire = Get(id);
	if (fire == nullptr || fire->object == entt::null)
	{
		return;
	}
	const float fraction = fire->FireFraction();
	const uint32_t turn = game_clock::Turn();
	const float dt = graphic::StepSeconds(graphic.steppedTurn, graphic.steppedFraction, turn, fraction, seconds);
	if ((graphic.flags & 2) != 0)
	{
		UpdateFlames(graphic, *fire, dt);
	}
	if ((graphic.flags & 8) != 0)
	{
		UpdateSteam(graphic, *fire, dt);
	}
	if ((graphic.flags & 4) != 0)
	{
		UpdateSmoke(graphic, *fire, dt);
	}
	// With flag bit 4 and the light map, stamped at LightMapAlpha of this frame's turn and fraction into the land light
	// map at the object (+ (10, 0, 10), centred, mode 1). (inferred) the stamp is at the object's position, and the
	// fire's id stands in for the low 16 bits of the fire graphic's identity
	if ((graphic.flags & 0x10) != 0 && graphic.lightMap)
	{
		const float turnTime = static_cast<float>(turn) + game_clock::TurnFraction();
		if (const auto alpha = graphic::LightMapAlpha(fraction, fire->charring, turnTime, fire->id); alpha.has_value())
		{
			// The translation of the drawn matrix: where the object is drawn
			land_light::AddStamp(DrawnObjectPosition(graphic.object) + glm::vec3(10.0f, 0.0f, 10.0f),
			                     graphic.lightMap->Frame(0).data(), graphic.lightMap->pitch, true, *alpha, 1);
		}
	}
	graphic.steppedTurn = turn;
	graphic.steppedFraction = fraction;
}

/// The fire draw through the renderer's PSys sprite path: one Z object per fire at the object, for the fires whose
/// objects are drawn this frame, in the order their objects are drawn (graphic::PrepareDraw)
void CollectFires(std::vector<particles::manager::Drawable>& out)
{
	auto& registry = Locator::entitiesRegistry::value();
	std::vector<const Graphic*> drawn;
	for (const auto& [id, graphic] : Graphics().AllGraphics())
	{
		if (graphic->drawn && registry.AllOf<components::Transform>(graphic->object))
		{
			drawn.push_back(graphic.get());
		}
	}
	std::ranges::stable_sort(drawn, {}, &Graphic::drawRank);
	for (const auto* graphic : drawn)
	{
		particles::manager::Drawable drawable {DrawnPosition(registry, graphic->object), {}};
		// The steam and smoke keep the origin of the last flame drawn before them (graphic::PrepareDraw)
		const glm::vec2 puffOrigin(0.0f, graphic->puffOriginY);
		// Flames, orange 0xFF713C, cell = int(fmod(-25 age, 32) + 32) (frame_anim::FireCell; cell 32 at age 0)
		// Flag bit 0: the flames follow the land like the morphed object (land_morph::Raised): H0 at the drawn object's
		// position, y = (H(flame) - H0) + y
		const auto ground = land_morph::CurrentAltitude();
		const float rockGround = (graphic->flags & 1) != 0 ? ground(glm::vec2(drawable.origin.x, drawable.origin.z)) : 0.0f;
		for (const auto& flame : graphic->flames)
		{
			auto position = WorldFlamePosition(graphic->object, flame.position, flame.index);
			if ((graphic->flags & 1) != 0)
			{
				position.y = land_morph::Raised(ground, position, rockGround);
			}
			const auto frame = static_cast<float>(graphics::frame_anim::FireCell(flame.age));
			drawable.atoms.push_back({&FlameCreator(), position, glm::mat3(1.0f), flame.scale * graphic->scaleMultiplier, 2.0f,
			                          static_cast<float>(flame.alpha), frame, graphic::k_FlameColour});
		}
		// White steam (additive), grey smoke (alpha 6), cell = int(fmod(25 age, 32)) (frame_anim::SteamCell)
		for (const auto& puff : graphic->steam)
		{
			const auto frame = static_cast<float>(graphics::frame_anim::SteamCell(puff.age));
			drawable.atoms.push_back({&SteamCreator(), puff.position, glm::mat3(1.0f), puff.scale, 2.0f,
			                          static_cast<float>(puff.alpha), frame, graphic::k_SteamColour, 0, nullptr, std::nullopt,
			                          puffOrigin});
		}
		for (const auto& puff : graphic->smoke) // grey 0x707070
		{
			const auto frame = static_cast<float>(graphics::frame_anim::SteamCell(puff.age));
			drawable.atoms.push_back({&SmokeCreator(), puff.position, glm::mat3(1.0f), puff.scale, 2.0f,
			                          static_cast<float>(puff.alpha), frame, graphic::k_SmokeColour, 0, nullptr, std::nullopt,
			                          puffOrigin});
		}
		if (!drawable.atoms.empty())
		{
			out.push_back(std::move(drawable));
		}
	}
}
} // namespace

std::optional<uint32_t> graphic::DrawRank(const graphics::ObjectListFrame& list, entt::entity object)
{
	if (list.LeftOut(object) || std::ranges::find(list.sunk, object) != list.sunk.end())
	{
		return std::nullopt;
	}
	uint32_t base = 0;
	for (const auto& part : {std::span<const entt::entity>(list.visited), std::span<const entt::entity>(list.tail),
	                         std::span<const entt::entity>(list.physics)})
	{
		if (const auto it = std::ranges::find(part, object); it != part.end())
		{
			return base + static_cast<uint32_t>(it - part.begin());
		}
		base += static_cast<uint32_t>(part.size());
	}
	return k_DrawnOutsideTheList;
}

void graphic::CarrySpriteOrigin(std::span<Graphic* const> inSubmitOrder, std::span<const glm::vec3> keyPoints,
                                const glm::vec3& camera, float& carried)
{
	graphics::zsort::Queue<Graphic*> queue;
	for (size_t i = 0; i < inSubmitOrder.size() && i < keyPoints.size(); ++i)
	{
		queue.Submit(inSubmitOrder[i], graphics::zsort::Key(keyPoints[i], camera));
	}
	for (const auto& entry : queue.Ordered())
	{
		Graphic& graphic = **entry.item;
		carried = SpriteOriginYAfterFlames(graphic, carried);
		graphic.puffOriginY = carried;
	}
}

void graphic::PrepareDraw(const graphics::ObjectListFrame& list, const glm::vec3& camera, std::optional<float> stepSeconds)
{
	auto& registry = Locator::entitiesRegistry::value();
	std::vector<std::pair<uint32_t, Graphic*>> drawnWithIds;
	for (auto& [id, graphic] : Graphics().AllGraphics())
	{
		const auto rank = DrawRank(list, graphic->object);
		graphic->drawn = rank.has_value() && registry.AllOf<components::Transform>(graphic->object);
		graphic->drawRank = rank.value_or(0);
		if (graphic->drawn)
		{
			drawnWithIds.emplace_back(id, graphic.get());
		}
	}
	// as CollectFires hands them to the depth sort, each keyed at where its object is drawn
	std::ranges::stable_sort(drawnWithIds, {}, [](const auto& entry) { return entry.second->drawRank; });
	// each object's draw steps its fire's graphic before drawing it: only the drawn fires move on, in the draw's order
	if (stepSeconds.has_value())
	{
		for (const auto& [id, graphic] : drawnWithIds)
		{
			StepGraphic(id, *graphic, *stepSeconds);
		}
	}
	std::vector<Graphic*> drawn;
	drawn.reserve(drawnWithIds.size());
	for (const auto& entry : drawnWithIds)
	{
		drawn.push_back(entry.second);
	}
	std::vector<glm::vec3> keyPoints;
	keyPoints.reserve(drawn.size());
	for (const auto* graphic : drawn)
	{
		keyPoints.push_back(DrawnPosition(registry, graphic->object));
	}
	float carried = Graphics().SpriteOriginY();
	CarrySpriteOrigin(drawn, keyPoints, camera, carried);
	Graphics().SetSpriteOriginY(carried);
}

uint8_t graphic::InitialFlags(entt::entity object)
{
	const auto& registry = Locator::entitiesRegistry::value();
	// The fire graphic starts with bits 1-4 on; bit 0 = the 3D object is morphed with the land (openblack's
	// MorphWithTerrain); then the object's fire drawing flags rewrite bits 1-4
	uint8_t flags = 0x1E;
	if (registry.AllOf<components::MorphWithTerrain>(object))
	{
		flags |= 1;
	}
	// A fireball: only its steam flag, packed as bit 3
	if (registry.AllOf<components::MagicFireBall>(object))
	{
		flags = static_cast<uint8_t>((flags & 0xE1) | 0x08);
	}
	return flags;
}

bool graphic::GetsLightMap(bool multiCellFixed, float radius2D)
{
	return multiCellFixed && radius2D > 2.0f;
}

void graphic::Create(FireEffect& fire)
{
	if (MeshOf(fire.object) == nullptr)
	{
		return; // no 3D object
	}
	if (!Graphics().GraphicSourceAdded())
	{
		Graphics().SetGraphicSourceAdded();
		particles::manager::AddDrawableSource(&CollectFires);
	}
	auto graphic = std::make_unique<Graphic>();
	graphic->object = fire.object;
	auto& registry = Locator::entitiesRegistry::value();
	graphic->flags = InitialFlags(fire.object);
	// The most flames: trees 2; else max(2D radius, height) < 3 ? 2 : 7
	const float radius = traits::Radius(fire.object);
	const float height = traits::Height(fire.object);
	const bool tree = registry.AnyOf<components::Tree, components::DeadTree>(fire.object);
	graphic->maxFlames = MaxFlames(tree, radius, height);
	graphic->localScale = ObjectFlameScale(fire.object);
	// S_LMFireBall (6, 3 bytes, 1 frame) loaded once, given when the object is a multi-cell fixed object and its 2D
	// radius is over 2
	if (GetsLightMap(fire::traits::IsMultiCellStatic(fire.object), radius))
	{
		graphic->lightMap = land_light::LoadBitmapFile("Spells/LightMaps/S_LMFireBall.raw", 6, 3, 1, 1);
	}
	Graphics().SetGraphic(fire.id, std::move(graphic));
}

void graphic::Destroy(FireEffect& fire)
{
	Graphics().EraseGraphic(fire.id);
}

float graphic::StepSeconds(std::optional<uint32_t> steppedTurn, float steppedFraction, uint32_t turn, float fraction,
                           float seconds)
{
	// The turns since its last step are counted unsigned; the catch-up is always a whole flame's life
	if (steppedTurn.has_value() && turn - *steppedTurn > k_CatchUpTurns && fraction != steppedFraction)
	{
		return seconds + k_FlameLife;
	}
	return seconds;
}

void graphic::Update(float seconds)
{
	for (auto& [id, graphic] : Graphics().AllGraphics())
	{
		StepGraphic(id, *graphic, seconds);
	}
}

void graphic::SetTurn(uint32_t turn)
{
	// OPENBLACK_FIRE_TRACE: what each burning object is drawing, so that the flames can be checked without a screenshot
	if (turn % 20 != 0 || !debug_env::TraceLogs(TraceEnabled(), "game"))
	{
		return;
	}
	auto& registry = Locator::entitiesRegistry::value();
	for (const auto& [id, graphic] : Graphics().AllGraphics())
	{
		const auto* transform = registry.TryGet<const components::Transform>(graphic->object);
		const glm::vec3 position = transform != nullptr ? transform->position : glm::vec3(0.0f);
		SPDLOG_LOGGER_INFO(spdlog::get("game"),
		                   "Fire: graphic of fire {} object {} at ({:.1f}, {:.1f}, {:.1f}): {} of {} flames (first scale "
		                   "{:.2f} alpha {}), {} steam, {} smoke",
		                   id, static_cast<int>(graphic->object), position.x, position.y, position.z, graphic->flames.size(),
		                   graphic->maxFlames, graphic->flames.empty() ? 0.0f : graphic->flames.front().scale,
		                   graphic->flames.empty() ? 0 : graphic->flames.front().alpha, graphic->steam.size(),
		                   graphic->smoke.size());
	}
}

void graphic::Clear()
{
	Graphics().ClearGraphics();
}

std::optional<glm::u8vec3> graphic::TreeDrawColour(entt::entity object)
{
	const auto* fire = Find(object);
	if (fire == nullptr)
	{
		return std::nullopt;
	}
	// Drawn instead of the plain brightness tint: 50 by default, above 0.9 life max(50, 255 - (1 - life) x 2550)
	// (truncated), then the unsigned min with the frame's tree brightness (ecs::TreeBrightness, the same value an
	// unburnt tree is multiplied by); the colour x that >> 8
	const float life = life::LifeOf(object);
	uint32_t grey = 50;
	if (life > 0.9f)
	{
		const float value = 255.0f - (1.0f - life) * 2550.0f;
		grey = value < 50.0f ? 50u : static_cast<uint32_t>(value);
	}
	grey = std::min(grey, static_cast<uint32_t>(ecs::TreeBrightness()));
	const auto g = static_cast<uint8_t>(grey);
	return glm::u8vec3(g, g, g);
}

std::optional<float> graphic::BurntTreeWidth(float life)
{
	if (life < 0.2f)
	{
		return 1.0f - (0.2f - life) * 5.0f;
	}
	return std::nullopt;
}

uint8_t graphic::BurningTreeAlphaRef(float temperature, float combustion)
{
	// the heat: 255 above 1.5 Tc, else (T - Tc) x 255 / (1.5 Tc - Tc) truncated (an unordered compare takes this branch)
	const float hot = combustion * 1.5f;
	int32_t heat = 255;
	if (!(temperature > hot))
	{
		const float above = (temperature - combustion) * 255.0f;
		heat = static_cast<int32_t>(above / (hot - combustion));
	}
	// 230 + (255 - 230) x heat x (1 / 255), each step in float, at most 254, then truncated
	constexpr float k_Base = 230.0f;
	constexpr float k_Cap = 254.0f;
	constexpr float k_InvByte = 1.0f / 255.0f; // 0.00392157
	// one step per statement, so that no multiply and add are fused
	const float scaled = (255.0f - k_Base) * static_cast<float>(heat);
	const float fraction = scaled * k_InvByte;
	float value = fraction + k_Base;
	if (!(value < k_Cap))
	{
		value = k_Cap;
	}
	return static_cast<uint8_t>(static_cast<int32_t>(value));
}

std::optional<uint8_t> graphic::TreeAlphaRef(entt::entity object)
{
	const auto* fire = Find(object);
	if (fire == nullptr)
	{
		return std::nullopt;
	}
	return BurningTreeAlphaRef(fire->temperature, traits::CombustionTemperature(object));
}

uint8_t graphic::CharringGrey(const FireEffect& fire)
{
	// k = (charring x 255 truncated toward zero) & 0xFF, then each channel ((unsigned)(-175 k) >> 8) - 1 = 255 - ceil(175 k /
	// 256): 255 at k = 0, 80 at k = 255
	const int charring = static_cast<int>(fire.charring * 255.0f) & 0xFF;
	return static_cast<uint8_t>(255 - (charring * 175 + 255) / 256);
}

uint32_t graphic::CharredColour(uint32_t colour, uint8_t grey)
{
	return argb_colour::MultiplyArgbShift8(colour, argb_colour::Argb(grey, grey, grey, 0xFF));
}

float graphic::SpriteOriginYAfterFlames(const Graphic& graphic, float carried)
{
	if (graphic.flames.empty())
	{
		return carried;
	}
	// the flames are drawn newest first, so the oldest is the last to set it
	constexpr float k_Height = 2.0f;
	const float size = graphic.flames.back().scale * graphic.scaleMultiplier;
	return k_Height * size * -1.0f;
}

float graphic::GlowNoise(float turnTime, uint32_t id)
{
	// (inferred) the fire's id stands in for the low 16 bits of the fire's identity, which the original takes from where
	// the fire is held in memory
	const float x = 0.6f * turnTime + static_cast<float>(id & 0xFFFF);
	return particles::noise::LinearValueNoise(x);
}

std::optional<float> graphic::LightMapAlpha(float fireFraction, float charring, float turnTime, uint32_t id)
{
	const float strength = 0.6f * fireFraction;
	const float alpha = strength * (1.0f + 0.2f * GlowNoise(turnTime, id)) * (1.0f - charring);
	if (!(alpha > 0.0f))
	{
		return std::nullopt;
	}
	return alpha < 1.0f ? alpha : 1.0f;
}

glm::u8vec3 graphic::CharringGlow(const FireEffect& fire, float turnTime)
{
	const float heat = 0.001f * fire.temperature;
	float value = heat * (1.0f + 0.2f * GlowNoise(turnTime, fire.id));
	value = !(value > 0.0f) ? 0.0f : (value < 1.0f ? value : 1.0f);
	const int c = static_cast<int>((1.0f - fire.charring) * value * 255.0f) & 0xFF;
	return glm::u8vec3(static_cast<uint8_t>(c * 180 / 256), static_cast<uint8_t>(c * 60 / 256), 0);
}
