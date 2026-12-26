/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <cstddef>
#include <cstdint>

#include <memory>
#include <optional>

#include "ECS/DynamicsWorld.h"
#include "ECS/Physics/DynamicsState.h"
#include "ECS/Systems/DynamicsSystemInterface.h"

#if !defined(LOCATOR_IMPLEMENTATIONS)
#error "Locator interface implementations should only be included in Locator.cpp, use interface instead."
#endif

namespace openblack::graphics
{
class L3DMesh;
}

namespace openblack::ecs::systems
{
/// The game's physics, with its state as the game starts it
class DynamicsSystem final: public DynamicsSystemInterface
{
public:
	/// The physics in the game's own world
	DynamicsSystem();
	/// The same in the world given
	explicit DynamicsSystem(std::unique_ptr<dynamics::World> world);

	[[nodiscard]] PhysicsClass ClassOf(entt::entity entity) override;
	void SetClassHooks(std::unique_ptr<PhysicsClassHooks> hooks) override;
	[[nodiscard]] PhysicsClassHooks& ClassHooks() override;
	void LoadConstants() override;
	[[nodiscard]] const openblack::physics::PhysicsData& Constants(int type) override;
	[[nodiscard]] int ConstantsType(entt::entity entity) override;
	[[nodiscard]] bool PhysicallyDestroysAbodes(entt::entity entity) override;
	[[nodiscard]] bool InteractsWithPhysicsObjects(entt::entity entity) override;
	[[nodiscard]] bool CanBecomeAPhysicsObject(entt::entity entity) override;
	[[nodiscard]] bool CanWakeKnockedProxy(entt::entity entity) override;
	/// Whether the resting body an object gets, for a moving body to hit, moves when hit: an object that can become a
	/// physics object and is not made immovable (SET_ID_MOVEABLE); one that is stays where it stands
	[[nodiscard]] bool ProxyBodyIsDynamic(entt::entity entity);
	[[nodiscard]] bool SetUpBody(entt::entity entity, openblack::physics::Body& body, bool dynamic) override;
	[[nodiscard]] float WeightOf(entt::entity entity) override;
	[[nodiscard]] float ObjectWeight(entt::entity entity) override;
	[[nodiscard]] float BodyMassOf(entt::entity entity) override;
	[[nodiscard]] const GObjectInfo* ObjectInfo(entt::entity entity) override;
	PhysicsEntry* AddObject(entt::entity entity, glm::vec3 velocity, glm::vec3 angularVelocity,
	                        entt::entity thrower = entt::null, bool fromHand = false,
	                        std::optional<PlayerNames> throwerPlayer = std::nullopt) override;
	PhysicsEntry* AddObject(entt::entity entity, glm::vec3 velocity, BodySpin spin, entt::entity thrower = entt::null,
	                        bool fromHand = false, std::optional<PlayerNames> throwerPlayer = std::nullopt) override;
	PhysicsEntry* InitialisePhysics(entt::entity entity, glm::vec3 velocity, glm::vec3 angularVelocity,
	                                std::optional<PlayerNames> throwerPlayer, entt::entity thrower) override;
	void InitialisePhysicsOfClass(PhysicsEntry& po, bool fromHand) override;
	void ThrowFromHandOfClass(entt::entity entity, bool dontReplant) override;
	void SyncTurnStart(PhysicsEntry& po) override;
	PhysicsEntry* AddDroppedObject(entt::entity entity, glm::vec3 velocity, glm::vec3 angularVelocity,
	                               std::optional<glm::vec3> angularMomentum) override;
	PhysicsEntry* AddDroppedObject(entt::entity entity, glm::vec3 velocity, BodySpin spin,
	                               std::optional<glm::vec3> angularMomentum) override;
	void RemoveObject(entt::entity entity) override;
	PhysicsEntry* FinishDroppedObject(PhysicsEntry& body, std::optional<glm::vec3> angularMomentum) override;
	void RemoveObjectWithEndPhysics(entt::entity entity) override;
	bool EndPhysicsAsObject(entt::entity entity) override;
	void RaiseClearOfWhatIsUnder(PhysicsEntry& po) override;
	[[nodiscard]] PhysicsEntry* Find(entt::entity entity) override;
	[[nodiscard]] bool IsFlying(entt::entity entity) const override;
	void FreezeMeltings() override;
	void KeepMeltingOf(entt::entity object) override;
	float PushObject(entt::entity object) override;
	[[nodiscard]] glm::mat3 RotationFromRows(entt::entity entity, const glm::mat3& rows) override;
	[[nodiscard]] glm::mat3 DrawQuarterTurn(const glm::mat3& rows) override;
	void CheckAllCreaturesForCatching(entt::entity object, PhysicsEntry& po) override;
	void ProcessTurn() override;
	void RecordHit(entt::entity hit, entt::entity hitter) override;
	void ForgetUnavailableHits() override;
	void ForgetHits() override;
	void RestoreHits(entt::entity hit, entt::entity hitter) override;
	[[nodiscard]] entt::entity GetHitObject() const override;
	[[nodiscard]] entt::entity GetObjectWhichHit() const override;
	void UpdateFrame(float turnFraction, float seconds) override;
	void ResetSimulation() override;
	void BeginPrediction(entt::entity object) override;
	void SetPrediction(entt::entity object, openblack::physics::Body body,
	                   std::vector<std::pair<glm::mat3, glm::vec3>> history) override;
	void EndPredictionOf(entt::entity object) override;
	[[nodiscard]] bool IsPredictionObject(entt::entity object) override;
	[[nodiscard]] std::optional<entt::entity> GetPredictionObject() override;
	void ForEachEntry(const std::function<void(const PhysicsEntry&)>& func) const override;
	void AddPuff(glm::vec3 position, glm::vec3 velocity, float size, uint32_t argb) override;
	void AddPuff(glm::vec3 position, glm::vec3 velocity, float size, uint32_t argb,
	             openblack::physics::turn::PuffKind kind) override;
	[[nodiscard]] glm::vec3 SyncedPuffVelocity() override;
	void ClearDust() override;
	void AddPlayerPuff(PlayerNames player, glm::vec3 position, float size, uint32_t argb,
	                   openblack::physics::turn::PuffKind kind) override;
	void SetPlayerPuffPoint(PlayerNames player, glm::vec3 point) override;
	void ClearPlayerPuffs() override;
	[[nodiscard]] size_t PlayerPuffCount(PlayerNames player) const override;
	uint64_t SnapshotDust(std::vector<physics::DustParticleDraw>& out) override;
	uint64_t SnapshotPlayerDust(std::vector<physics::PlayerDustDraw>& out) override;
	[[nodiscard]] std::optional<physics::DustParticleDraw> AddedSprite(glm::vec3 position, float halfSize, uint32_t argb,
	                                                                   uint32_t cell) override;
	void PlayAnimEffect(const std::array<int32_t, 5>& key, entt::entity owner, glm::vec3 at, bool track) override;
	[[nodiscard]] physics::State& GetState() noexcept override { return _state; }

private:
	/// (debug, OPENBLACK_PHYSICS_TRACE) logs a thing drawn melted that keeps the land of before a change
	void TraceKeptLand(entt::entity object, uint32_t version) const;
	// The turn's steps and the helpers they share
	[[nodiscard]] DynamicsSystemInterface& Dynamics();
	[[nodiscard]] physics::State& PhysicsState();
	/// The entry of a live object in the physics, none for another (Find and the const questions)
	[[nodiscard]] PhysicsEntry* EntryOf(entt::entity entity) const;
	[[nodiscard]] std::optional<graphics::TextureHandle> DustTexture();
	/// The sheet's colours, Data/blobs.raw, which a drop is drawn with over the alpha of DustTexture
	[[nodiscard]] std::optional<graphics::TextureHandle> DropTexture();
	/// A drop's step: falling until it reaches the land, then sliding on it
	void UpdateDrop(physics::DustPuff& drop, float seconds);
	[[nodiscard]] int CollideSoundType(entt::entity entity);
	void AttemptCollisionSound(const PhysicsEntry& po);
	void UpdateDust(float seconds);
	/// One pool of puffs moved on by the frame's game time; a puff past its kind's life goes
	void UpdatePuffs(std::vector<physics::DustPuff>& pool, float seconds);
	/// A puff added to a pool that is not full, as AddPuff adds one to the dust's
	void AddPuffTo(std::vector<physics::DustPuff>& pool, glm::vec3 position, glm::vec3 velocity, float size, uint32_t argb,
	               openblack::physics::turn::PuffKind kind);
	/// A pool's puffs as they are drawn, added to `out`
	/// The puffs' draws; how many drops took the C runtime's draw for their frame
	uint64_t SnapshotPuffs(const std::vector<physics::DustPuff>& pool, std::vector<physics::DustParticleDraw>& out);
	void EndPrediction();
	[[nodiscard]] const graphics::L3DMesh* MeshOf(entt::entity entity);
	[[nodiscard]] bool MeshIs(entt::entity entity, uint32_t meshIndex);
	[[nodiscard]] const GObjectInfo* InfoOf(entt::entity entity);
	/// Whether the thing is a creed: a mobile object made from a row of the creed's kind
	[[nodiscard]] bool IsCreed(entt::entity entity) const;
	/// Whether the thing is the bonfire: a mobile static of the bonfire's row
	[[nodiscard]] bool IsBonfire(entt::entity entity) const;
	bool SetUpBodyOf(entt::entity entity, openblack::physics::Body& body, bool dynamic, bool handPose = false);
	/// The model a body of the thing is made from: its drawn one, or an animated scenery's collision model for its state
	[[nodiscard]] const graphics::L3DMesh* ShapeMeshOf(entt::entity entity, const graphics::L3DMesh& mesh);
	/// The raise of each of a model's points that follows the land: the ones kept before the land changed, else from the
	/// land under the object's own placement now
	[[nodiscard]] std::vector<float> MeltingRaisesOf(entt::entity entity, std::span<const glm::vec3> positions);
	void SyncTransform(const PhysicsEntry& po);
	bool ReactToPhysicsImpact(PhysicsEntry& po);
	entt::entity EndPhysicsOfClass(PhysicsEntry& po, bool turnStop);
	entt::entity EndPhysics(PhysicsEntry& po, bool turnStop);
	/// Whether the object is one that breaks buildings (nothing is known of an object already gone)
	[[nodiscard]] bool BreaksBuildings(entt::entity entity);
	void ForgetAsBuildingHitter(entt::entity object, bool breaksBuildings);
	/// Whether the scripts' hit record may hold the object: physics::turn::IsAvailableToHitRecord on it, and a valid one
	[[nodiscard]] bool IsAvailableToHitRecord(entt::entity entity) const;
	void RemoveAt(size_t index);
	/// The object's InPhysics tag set again from the list and the carry: there while it has a moving body or is carried
	void SyncInPhysics(entt::entity entity);
	/// RemoveObject's work on the entry at index, which AddObject also does on a resting body it replaces (all but the
	/// buildings forgetting their hitter, which only RemoveObject does)
	void TakeOutAt(size_t index);
	void MakeSureEndSlotIsFree();
	void AddProxy(entt::entity entity);
	/// startSpin: the spin the class's start in the world is given (the BodySpin's w; zero for the world-omega callers)
	PhysicsEntry* Add(entt::entity entity, glm::vec3 velocity, glm::vec3 angularVelocity, entt::entity thrower, bool fromHand,
	                  std::optional<PlayerNames> throwerPlayer, bool spreadReaction, bool initialiseClass,
	                  glm::vec3 startSpin = glm::vec3(0.0f));
	void BeginTurn();
	void Substep();
	void EndTurn();
	/// The end of a turn's work on these bodies (physics::turn::EndOfTurnSteps)
	class EndTurnSteps;

	std::unique_ptr<dynamics::World> _world;
	physics::State _state;
	/// A turn's steps and its end are running: nothing leaves the list then
	bool _inTurnUpdate {false};
	/// The scripts' record (RecordHit)
	entt::entity _hitObject {entt::null};
	entt::entity _objectWhichHit {entt::null};
};
} // namespace openblack::ecs::systems
