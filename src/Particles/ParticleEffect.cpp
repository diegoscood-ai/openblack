/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ParticleEffect.h"

#include <cassert>
#include <cmath>
#include <cstdlib>

#include <algorithm>
#include <functional>
#include <map>
#include <numbers>
#include <optional>
#include <string>
#include <utility>

#include <glm/geometric.hpp>
#include <glm/gtx/euler_angles.hpp>
#include <glm/gtx/rotate_vector.hpp>
#include <spdlog/spdlog.h>

#include "3D/LandIslandInterface.h"
#include "3D/MapCoords.h"
#include "3D/ObjectMatrix.h"
#include "Audio/Services/SpellSounds.h"
#include "Common/ProcessLogOnce.h"
#include "Common/StringUtils.h"
#include "Creators/Mesh.h"
#include "Debug/DebugEnv.h"
#include "Debug/TraceLog.h"
#include "ECS/Systems/HandSystemInterface.h"
#include "FadeMaths.h"
#include "FileSystem/FileSystemInterface.h"
#include "Graphics/ArgbColour.h"
#include "Locator.h"
#include "Noise.h"
#include "ParticleRegistry.h"
#include "PlayerSymbol.h"
#include "Resources/Loaders.h"
#include "Resources/ResourcesInterface.h"
#include "Rules/Shield.h"
#include "Rules/SurfRevol.h"
#include "SoundAction.h"
#include "SphereAnglesData.h"
#include "SubCollectionWalk.h"

using namespace openblack::particles;

namespace
{
/// An atom drawn as a player's symbol: its glows and its symbol at its drawn place and size, the symbol's colour its
/// own with the drawn alpha (a byte, truncated); nothing at no alpha or no size
void AppendPlayerSymbol(const Atom& atom, const glm::vec3& position, float scale, float alpha,
                        std::vector<Effect::DrawAtom>& out)
{
	const auto byte = static_cast<uint32_t>(std::clamp(alpha, 0.0f, 255.0f));
	if (byte == 0 || !(scale > 0.0f))
	{
		return;
	}
	const uint32_t argb = openblack::argb_colour::Argb(atom.colour[0], atom.colour[1], atom.colour[2], byte);
	const auto colours = player_symbol::ColoursOf(player_symbol::ColourOf(atom.playerSymbol->player), argb);
	player_symbol::Draw(*atom.playerSymbol, position, scale, colours, &atom, out);
}

/// An atom with a DrawOffset is drawn that much away from its position, every frame. The offset reads the local
/// player's hand: here the hand of the HandSystem, the one the spells' process info comes from. No hand system (the
/// tests): none.
/// `hand`: the frame's copy of its position (the draw's), or nullptr for the live one
/// The place of a drawn matrix: its translation
glm::vec3 DrawnPlace(const saved_draw::SavedDraw& drawn)
{
	return saved_draw::Place(drawn);
}

/// The rows of a drawn matrix, as glm keeps them (row k of the original's matrix is column k here)
glm::mat3 DrawnRows(const saved_draw::SavedDraw& drawn)
{
	return saved_draw::Rows(drawn);
}

glm::vec3 DrawOffsetOf(const Atom& atom, const std::optional<glm::vec3>* hand)
{
	// a decaying offset was worked out from the hand when it was made, and reads it no more
	if (atom.decayingOffset.has_value())
	{
		return atom.decayingOffset->current;
	}
	if (!atom.drawOffset.has_value())
	{
		return glm::vec3(0.0f);
	}
	if (hand != nullptr)
	{
		return hand->has_value() ? atom.drawOffset->GetOffset(**hand) : glm::vec3(0.0f);
	}
	if (!openblack::Locator::handSystem::has_value())
	{
		return glm::vec3(0.0f);
	}
	return atom.drawOffset->GetOffset(glm::vec3(openblack::Locator::handSystem::value().GetHandMatrix()[3]));
}

// The window rules (FadeAlpha, ChangeScale): lerp inside [start, stop], the stop value on the
// first step past stop, nothing otherwise
bool Window(float t, float dt, float start, float stop, float from, float to, float& out)
{
	if (t >= start && t <= stop)
	{
		out = stop > start ? from + (t - start) / (stop - start) * (to - from) : to;
		return true;
	}
	if (t > stop && t - dt <= stop)
	{
		out = to;
		return true;
	}
	return false;
}

// ---- create rules and emitters (AtomCreateRule: NextGroups, PCreator) ----
class CreateRule: public Modifier
{
public:
	explicit CreateRule(const Object& object)
	    : creator(object.String("PCreator"))
	    , nextGroups(object.IntArray("NextGroups"))
	{
	}
	[[nodiscard]] bool Creates() const override { return true; }
	std::string creator;
	std::vector<int> nextGroups;
};

/// CreateRuleAnAtom: one atom at the spawn point + offset, once, with its SoundOfCreate (sized by SoundRadiusFP when it
/// has one; defaults small 200, medium 500)
class CreateRuleAnAtom final: public CreateRule
{
public:
	explicit CreateRuleAnAtom(const Object& object)
	    : CreateRule(object)
	    , offset(object.Float("OffsetX", 0.0f), object.Float("OffsetY", 0.0f), object.Float("OffsetZ", 0.0f))
	    , scale(object.String("InitScaleFP"))
	    , sound(ReadSoundAction(object, "SoundOfCreate"))
	    , soundRadius(object.String("SoundRadiusFP"))
	    , soundSmall(object.Float("SoundRadiusSmall", 200.0f))
	    , soundMedium(object.Float("SoundRadiusMedium", 500.0f))
	{
	}
	bool ModifyCollection(Effect& effect, Collection& collection, Collection::Slot& /*slot*/) const override
	{
		auto& atom = effect.NewAtom(collection, effect.FindCreator(creator), nextGroups);
		atom.position += offset;
		atom.baseScale *= effect.FloatProvider(scale, 1.0f);
		auto action = sound;
		if (!soundRadius.empty())
		{
			action.size = openblack::audio::spell_sounds::SizeFromRadius(effect.FloatProvider(soundRadius, 0.0f), soundSmall,
			                                                             soundMedium);
		}
		openblack::audio::spell_sounds::StartSound(effect, atom, action);
		return false;
	}
	glm::vec3 offset;
	std::string scale;
	SoundAction sound;
	std::string soundRadius;
	float soundSmall;
	float soundMedium;
};

/// CreateRuleSphere: NumAtoms atoms inside a ball, once
class CreateRuleSphere final: public CreateRule
{
public:
	explicit CreateRuleSphere(const Object& object)
	    : CreateRule(object)
	    , count(object.Int("NumAtoms", 1))
	    , radius(object.Float("Radius", 1.0f))
	    , radiusScale(object.String("RadiusScaleFP"))
	    , scale(object.String("InitScaleFP"))
	    , frameFromIndex(object.Bool("SetInitFrameFromIndex", false))
	    , sound(ReadSoundAction(object, "SoundOfCreate"))
	{
	}
	bool ModifyCollection(Effect& effect, Collection& collection, Collection::Slot& /*slot*/) const override
	{
		const float r = radius * effect.FloatProvider(radiusScale, 1.0f);
		for (int i = 0; i < count; ++i)
		{
			auto& atom = effect.NewAtom(collection, effect.FindCreator(creator), nextGroups);
			atom.position += effect.RandomInBall() * r;
			atom.baseScale *= effect.FloatProvider(scale, 1.0f);
			if (frameFromIndex && atom.creator != nullptr && atom.creator->numFrames > 0)
			{
				atom.frame = static_cast<float>((count - 1 - i) % atom.creator->numFrames);
			}
			if (i == 0)
			{
				// (inferred) the first atom only
				openblack::audio::spell_sounds::StartSound(effect, atom, sound);
			}
		}
		return false;
	}
	int count;
	float radius;
	std::string radiusScale;
	std::string scale;
	bool frameFromIndex;
	SoundAction sound;
};

/// The emitter rules' emission timing and the emitters (simple, disk, conical, spreading disk)
class Emitter final: public CreateRule
{
public:
	using Shape = EmitterShape;
	Emitter(const Object& object, Shape shape)
	    : CreateRule(object)
	    , shape(shape)
	    , frequency(object.Float("EmissionFreq", 0.001f))
	    , maxAtoms(object.Int("MaxAtoms", -1))
	    , maxTotal(object.Int("MaxTotalAtomsToEmit", -1))
	    , randomise(object.Bool("Randomise", true))
	    , multiple(EmitsSeveralAStep(shape, object.Bool("AllowMultipleEmits", false)))
	    , visible(object.Bool("InitiallyVisible", true))
	    , speed(object.Float("Speed", 1.0f))
	    , radius(object.Float("Radius", 0.0f))
	    // SpreadingDiskEmitter: StartRadius, StopRadius, Height. Its StartTime and StopTime are properties the class
	    // never reads
	    , startRadius(object.Float("StartRadius", 0.0f))
	    , stopRadius(object.Float("StopRadius", 0.0f))
	    , height(object.Float("Height", 0.0f))
	    , spread(object.Float("Spread", 0.0f))
	    , sound(ReadSoundAction(object, "SoundEmission"))
	{
	}
	[[nodiscard]] RuleData SavedData() const override { return RuleData::Emitter; }
	// slot.state: x = next emission time, y = emitted count; the original makes its data on the first call
	bool ShouldEmit(Effect& effect, Collection& collection, Collection::Slot& slot) const
	{
		const float age = effect.CollectionAge(collection);
		collection.NoteDataMade(this);
		if (slot.first)
		{
			slot.state.x = age;
			slot.first = false;
		}
		if (maxTotal != -1 && slot.state.y >= static_cast<float>(maxTotal))
		{
			return false;
		}
		if (age + effect.GetDt() <= slot.state.x)
		{
			return false;
		}
		if (maxAtoms >= 0 && static_cast<int>(collection.atoms.size()) > maxAtoms)
		{
			return false;
		}
		slot.state.x += (1.0f / std::max(frequency, 1e-6f)) * (randomise ? 0.5f + effect.Random(0.5f) : 1.0f);
		slot.state.y += 1.0f;
		return true;
	}
	bool ModifyCollection(Effect& effect, Collection& collection, Collection::Slot& slot) const override
	{
		if (!effect.ConditionForCollection(condition, collection))
		{
			return true;
		}
		// an emitter with no creator comes off the collection before it emits, every shape alike
		if (effect.FindCreator(creator) == nullptr)
		{
			return false;
		}
		int guard = 0;
		while (ShouldEmit(effect, collection, slot) && guard++ < 256)
		{
			auto& atom = effect.NewAtom(collection, effect.FindCreator(creator), nextGroups);
			atom.visible = visible;
			switch (shape)
			{
			case Shape::Simple:
			{
				const glm::vec3 d = effect.RandomInBall();
				atom.velocity =
				    (glm::length(d) > 1e-5f ? glm::normalize(d) : glm::vec3(0.0f, 1.0f, 0.0f)) * effect.Random(speed);
				break;
			}
			case Shape::Disk:
			{
				const float angle = effect.Random(2.0f * std::numbers::pi_v<float>);
				const float r = effect.Random(radius);
				atom.position += glm::vec3(std::cos(angle) * r, height, std::sin(angle) * r);
				break;
			}
			case Shape::SpreadingDisk:
			{
				// r = random(StartRadius, StopRadius), theta = random(2 pi); the atom's point moves by
				// (cos theta r, Height, sin theta r)
				const float r = startRadius + effect.Random(stopRadius - startRadius);
				const float angle = effect.Random(2.0f * std::numbers::pi_v<float>);
				atom.position += glm::vec3(std::cos(angle) * r, height, std::sin(angle) * r);
				break;
			}
			case Shape::Conical:
			{
				const float phi = effect.Random(spread);
				const float theta = effect.Random(2.0f * std::numbers::pi_v<float>);
				const float s = speed * (0.66f + effect.Random(0.33f));
				atom.velocity = s * glm::vec3(std::sin(phi) * std::cos(theta), std::cos(phi), std::sin(phi) * std::sin(theta));
				if (radius > 0.0f)
				{
					const float r = effect.Random(radius);
					atom.position += glm::vec3(std::cos(theta) * r, 0.0f, std::sin(theta) * r);
				}
				break;
			}
			}
			if (shape == Shape::Conical)
			{
				openblack::audio::spell_sounds::StartSound(effect, atom, sound); // the conical emitter: each atom
			}
			if (!multiple)
			{
				break;
			}
		}
		return true;
	}
	Shape shape;
	float frequency;
	int maxAtoms;
	int maxTotal;
	bool randomise;
	bool multiple;
	bool visible;
	float speed;
	float radius;
	float startRadius, stopRadius;
	float height;
	float spread;
	SoundAction sound;
};

/// WillowWisp: atoms emitted along the path of the parent atom (the origin without one). Its collection data: the
/// last position (slot.state xyz), the amount emitted so far (slot.extra.x), the atoms made (slot.extra.y), "first"
/// (slot.first). SmoothingValue and AccelerationForCast are not read, and MaxAtoms is no cap: it only sets the rate.
class WillowWisp final: public CreateRule
{
public:
	explicit WillowWisp(const Object& object)
	    : CreateRule(object)
	    , maxAtoms(object.Int("MaxAtoms", 10))
	    , dieAge(object.Float("DieAge", 1.0f))
	    , speed(object.Float("Speed", 0.0f))
	    , maxSpeed(object.Float("MaxSpeed", 1e6f))
	    , randomSpeed(object.Float("RandomSpeed", 0.0f))
	    , randomRadiusMin(object.Float("RandomRadiusMin", 0.0f))
	    , randomRadiusMax(object.Float("RandomRadiusMax", 0.0f))
	    , deleteAtDieAge(object.Bool("DeleteAtomsAtDieAge", false))
	    , moving(object.Bool("EmitDueToMoving", false))
	    , movingDistance(object.Float("EmitDueToMovingDist", 1.0f))
	    , movingMaxRate(object.Float("EmitDueToMovingMaxRate", 0.0f)) // (inferred) default; 0 = no cap
	    , randomiseOrientation(object.Bool("RandomiseInitOrientation", false))
	    , useParentScale(object.Bool("UseParentScale", false))
	    , addCastVelocity(object.Bool("AddCastVelToInitPos", false))
	    , emitCondition(object.String("EmitConditionOfParent"))
	    , doDrawOffsets(object.Bool("DoDrawOffsets", false))
	    , adjustScale(object.String("AdjustInitialScale"))
	    , adjustRandomVelocity(object.String("AdjustInitialRandomVel"))
	    , sound(ReadSoundAction(object, "SoundEmission"))
	    , drawOnFirstUpdate(object.Bool("DrawOnFirstUpdate", false)) // every shipped file sets it
	{
	}
	[[nodiscard]] RuleData SavedData() const override { return RuleData::WillowWisp; }
	bool ModifyCollection(Effect& effect, Collection& collection, Collection::Slot& slot) const override
	{
		// its data, made on the first call
		collection.NoteDataMade(this);
		if (deleteAtDieAge)
		{
			std::erase_if(collection.atoms, [&](const auto& atom) {
				if (effect.AtomAge(*atom) <= dieAge)
				{
					return false;
				}
				effect.NotifyAtomRemoved(*atom);
				return true;
			});
		}
		// The parent's current position and velocity
		const glm::vec3 parent = collection.parent != nullptr ? effect.GlobalPosition(*collection.parent) : effect.GetOrigin();
		const glm::vec3 parentVelocity = collection.parent != nullptr ? collection.parent->velocity : glm::vec3(0.0f);
		glm::vec3 base = parentVelocity * speed;
		if (glm::dot(base, base) > maxSpeed * maxSpeed && base != glm::vec3(0.0f))
		{
			base *= maxSpeed / glm::length(base);
		}
		if (slot.first)
		{
			slot.state = glm::vec4(parent, 0.0f);
		}
		const glm::vec3 last(slot.state);
		const float dt = effect.GetDt();
		// MaxAtoms / DieAge (the original has no guard either)
		const float rate = static_cast<float>(maxAtoms) / dieAge;
		// EmitConditionOfParent: tested on the parent atom (none: nothing is emitted)
		const bool emit = emitCondition.empty() ||
		                  (collection.parent != nullptr && effect.ConditionForAtom(emitCondition, *collection.parent));
		if (emit)
		{
			float amount = dt * rate;
			if (moving && movingDistance != 0.0f)
			{
				float moved =
				    glm::distance(parent, last) * (adjustScale.empty() ? 1.0f : effect.FloatProvider(adjustScale, 1.0f));
				moved /= movingDistance;
				if (movingMaxRate != 0.0f)
				{
					moved = std::min(moved / dt, movingMaxRate) * dt;
				}
				amount = std::max(amount, moved);
			}
			const float before = slot.extra.x;
			slot.extra.x += amount;
			const float after = slot.extra.x;
			while (after - 1.0f > slot.extra.y)
			{
				slot.extra.y += 1.0f;
				auto& atom = effect.NewAtom(collection, effect.FindCreator(creator), nextGroups);
				atom.drawOnFirstUpdate = drawOnFirstUpdate;
				glm::vec3 position = parent;
				if (after != before)
				{
					// along last -> P, and aged by (made - before) x dt / (after - before) (birth = time - that)
					const float fraction = (slot.extra.y - before) / (after - before);
					position = last + (parent - last) * fraction;
					atom.birth -= fraction * dt;
				}
				if (randomRadiusMax > 0.0f)
				{
					const float angle = effect.Random(2.0f * std::numbers::pi_v<float>);
					const float radius = randomRadiusMin + effect.Random(randomRadiusMax - randomRadiusMin);
					position += glm::vec3(std::cos(angle) * radius, 0.0f, std::sin(angle) * radius);
				}
				// The point in the ball is drawn before the speed. Two statements keep this order, because the operands of a
				// product have no fixed order of evaluation.
				glm::vec3 random = effect.RandomInBall();
				random *= effect.Random(randomSpeed);
				if (!adjustRandomVelocity.empty())
				{
					random *= effect.FloatProvider(adjustRandomVelocity, 1.0f);
				}
				atom.velocity = base + random;
				if (addCastVelocity)
				{
					// From the parent's place across the ground, the height kept: the place along the path
					// and the random radius are dropped there
					position.x = parent.x;
					position.z = parent.z;
					position += atom.velocity * dt;
				}
				if (!collection.hierarchy)
				{
					atom.position = position;
				}
				if (randomiseOrientation)
				{
					// Three random angles in [0, 2 pi): the first draw is z, the second y, the third x; then
					// RotationXYZ(x, y, z) = Rz(-z) Ry(-y) Rx(-x)
					const float z = effect.Random(2.0f * std::numbers::pi_v<float>);
					const float y = effect.Random(2.0f * std::numbers::pi_v<float>);
					const float x = effect.Random(2.0f * std::numbers::pi_v<float>);
					atom.rotation = openblack::affine::RotationXYZ(x, y, z);
				}
				if (!adjustScale.empty())
				{
					atom.baseScale *= effect.FloatProvider(adjustScale, 1.0f);
				}
				if (useParentScale && collection.parent != nullptr)
				{
					atom.baseScale *= collection.parent->ruleScale * collection.parent->baseScale;
				}
				// DoDrawOffsets, cast from this computer's hand: the atom is drawn from the hand to its place, the
				// offset decaying (Atom::DecayingDrawOffset)
				if (doDrawOffsets && effect.IsMyInterfaceCasting() && openblack::Locator::handSystem::has_value())
				{
					const glm::vec3 hand(openblack::Locator::handSystem::value().GetHandMatrix()[3]);
					atom.drawOffset.reset();
					atom.decayingOffset = Atom::DecayingDrawOffset::From(hand - position);
					atom.decayingOffset->id = effect.NewDrawOffsetId();
				}
				openblack::audio::spell_sounds::StartSound(effect, atom, sound); // each atom
			}
		}
		slot.first = false;
		slot.state = glm::vec4(parent, 0.0f);
		return true;
	}
	int maxAtoms;
	float dieAge;
	float speed;
	float maxSpeed;
	float randomSpeed;
	float randomRadiusMin;
	float randomRadiusMax;
	bool deleteAtDieAge;
	bool moving;
	float movingDistance;
	float movingMaxRate;
	bool randomiseOrientation;
	bool useParentScale;
	bool addCastVelocity;
	std::string emitCondition;
	/// DoDrawOffsets: an atom made for a cast from this computer's hand is drawn from the hand (off unless set)
	bool doDrawOffsets;
	std::string adjustScale;
	std::string adjustRandomVelocity;
	SoundAction sound;
	/// DrawOnFirstUpdate: the atoms it makes are drawn after their first step already
	bool drawOnFirstUpdate;
};

// ---- remove rules ----
class RemoveOldAge final: public Modifier
{
public:
	explicit RemoveOldAge(const Object& object)
	    : dieAge(object.Float("DieAge", 1.0f))
	{
	}
	bool ModifyAtom(Effect& effect, Atom& atom, Collection::Slot& /*slot*/) const override
	{
		return effect.AtomAge(atom) <= dieAge;
	}
	float dieAge;
};

class RemoveAfterCloseDown final: public Modifier
{
public:
	explicit RemoveAfterCloseDown(const Object& object)
	    : delay(object.Float("Delay", 0.0f))
	{
	}
	bool ModifyAtom(Effect& effect, Atom& /*atom*/, Collection::Slot& /*slot*/) const override
	{
		return !(effect.Closing() && effect.GetAge() - effect.GetCloseAge() > delay);
	}
	float delay;
};

/// RemoveRuleAfterConditionTrue: once ConditionForRemove holds (or there is none) the time is kept, and Delay after it
/// the atom goes. (inferred) the latch and the delay
class RemoveAfterConditionTrue final: public Modifier
{
public:
	explicit RemoveAfterConditionTrue(const Object& object)
	    : delay(object.Float("Delay", 0.0f))
	    , conditionForRemove(object.String("ConditionForRemove"))
	{
	}
	bool ModifyAtom(Effect& effect, Atom& atom, Collection::Slot& /*slot*/) const override
	{
		auto& data = atom.data[this];
		if (data.x == 0.0f && (conditionForRemove.empty() || effect.ConditionForAtom(conditionForRemove, atom)))
		{
			data = glm::vec4(1.0f, effect.GetAge(), 0.0f, 0.0f);
		}
		return data.x == 0.0f || effect.GetAge() - data.y <= delay;
	}
	float delay;
	std::string conditionForRemove;
};

class RemoveProb final: public Modifier
{
public:
	explicit RemoveProb(const Object& object)
	    : frequency(object.Float("RemoveFreq", 0.0f))
	    , minAtoms(object.Int("MinAtoms", 0))
	{
	}
	bool ModifyAtom(Effect& effect, Atom& atom, Collection::Slot& /*slot*/) const override
	{
		return !(static_cast<int>(atom.collection->atoms.size()) > minAtoms &&
		         effect.Random(1.0f) < effect.GetDt() * frequency);
	}
	float frequency;
	int minAtoms;
};

/// LandscapeCollide: an atom under the land is deleted; with SendEvent the spell first gets event 3 at
/// the atom's global position with its last global movement, strength 1, no shield check
class LandscapeCollide final: public Modifier
{
public:
	explicit LandscapeCollide(const Object& object)
	    : sendEvent(object.Bool("SendEvent", false))
	{
	}
	bool ModifyAtom(Effect& effect, Atom& atom, Collection::Slot& /*slot*/) const override
	{
		if (!openblack::Locator::terrainSystem::has_value())
		{
			return true;
		}
		const auto p = effect.GlobalPosition(atom);
		if (p.y >= openblack::Locator::terrainSystem::value().GetHeightAt(glm::vec2(p.x, p.z)))
		{
			return true;
		}
		if (sendEvent)
		{
			// Its last global movement (inferred: the atom's velocity over this step)
			const SpellEventInfo event {
			    .type = SpellEventInfo::Type::Landed, .position = p, .velocity = atom.velocity * effect.GetDt()};
			effect.SendSpellEvent(event);
		}
		return false;
	}
	bool sendEvent;
};

// ---- appearance ----
class FadeAlpha final: public Modifier
{
public:
	explicit FadeAlpha(const Object& object)
	    : start(object.Float("StartTime", 0.0f))
	    , stop(object.Float("StopTime", 1.0f))
	    , from(static_cast<float>(object.Int("StartAlpha", 255)))
	    , to(static_cast<float>(object.Int("StopAlpha", 0)))
	{
	}
	bool ModifyAtom(Effect& effect, Atom& atom, Collection::Slot& /*slot*/) const override
	{
		float alpha = 0.0f;
		if (Window(effect.AtomAge(atom), effect.GetDt(), start, stop, from, to, alpha))
		{
			atom.colour[3] = static_cast<uint8_t>(std::clamp(std::trunc(alpha), 0.0f, 255.0f));
		}
		return true;
	}
	float start, stop, from, to;
};

class FadeCollectionAlpha final: public Modifier
{
public:
	explicit FadeCollectionAlpha(const Object& object)
	    : start(object.Float("StartTime", 0.0f))
	    , stop(object.Float("StopTime", 1.0f))
	    , from(static_cast<float>(object.Int("StartAlpha", 255)))
	    , to(static_cast<float>(object.Int("StopAlpha", 0)))
	    , afterCloseDown(object.Bool("TimesAreAfterCloseDown", false))
	    , holdAfterStop(object.Bool("SetAlphaAfterStopTime", false))
	{
	}
	bool ModifyCollection(Effect& effect, Collection& collection, Collection::Slot& /*slot*/) const override
	{
		float tau = effect.CollectionAge(collection);
		if (afterCloseDown)
		{
			if (!effect.Closing())
			{
				return true;
			}
			tau = std::max(0.0f, effect.GetAge() - effect.GetCloseAge());
		}
		// unlike an atom's fade, the window's last step already takes the stop alpha, and past the window only the hold
		// sets it
		if (const auto alpha = maths::CollectionFadeAlpha(tau, effect.GetDt(), start, stop, from, to, holdAfterStop))
		{
			collection.alpha = std::clamp(std::trunc(*alpha), 0.0f, 255.0f);
		}
		return true;
	}
	float start, stop, from, to;
	bool afterCloseDown, holdAfterStop;
};

/// FadeOutOnceConditionTrue: once ConditionStartFadeOut holds (or there is none) the age, alpha
/// and scale are kept, and it fades out over TimeToFadeOut from there
class FadeOutOnceConditionTrue final: public Modifier
{
public:
	explicit FadeOutOnceConditionTrue(const Object& object)
	    : time(object.Float("TimeToFadeOut", 2.0f)) // the original's constructor's; every shipped file sets it
	    , fadeAlpha(object.Bool("FadeAlpha", true))
	    , shrink(object.Bool("ShrinkScale", false))
	    , conditionStartFadeOut(object.String("ConditionStartFadeOut"))
	{
	}
	[[nodiscard]] RuleData SavedData() const override { return RuleData::FadeOut; }
	bool ModifyAtom(Effect& effect, Atom& atom, Collection::Slot& /*slot*/) const override
	{
		// its data, made on the first call
		atom.NoteDataMade(this);
		auto& data = atom.data[this]; // x: latched, y: age0, z: alpha0, w: scale0
		if (data.x == 0.0f && (conditionStartFadeOut.empty() || effect.ConditionForAtom(conditionStartFadeOut, atom)))
		{
			data = glm::vec4(1.0f, effect.AtomAge(atom), atom.colour[3], atom.ruleScale);
		}
		if (data.x == 0.0f || !(fadeAlpha || shrink))
		{
			return true;
		}
		// the fraction of the time gone since it started, divided by the time as it is (no shipped file sets it to 0)
		const float f = std::clamp((effect.AtomAge(atom) - data.y) / time, 0.0f, 1.0f);
		if (fadeAlpha)
		{
			atom.colour[3] = static_cast<uint8_t>(data.z * (1.0f - f));
		}
		if (shrink)
		{
			atom.ruleScale = data.w * (1.0f - f);
		}
		return true;
	}
	float time;
	bool fadeAlpha, shrink;
	std::string conditionStartFadeOut;
};

class ChangeScale final: public Modifier
{
public:
	explicit ChangeScale(const Object& object)
	    : start(object.Float("StartTime", 0.0f))
	    , stop(object.Float("StopTime", 1.0f))
	    , from(object.Float("StartScale", 1.0f))
	    , to(object.Float("StopScale", 1.0f))
	{
	}
	bool ModifyAtom(Effect& effect, Atom& atom, Collection::Slot& /*slot*/) const override
	{
		float scale = 1.0f;
		if (Window(effect.AtomAge(atom), effect.GetDt(), start, stop, from, to, scale))
		{
			atom.ruleScale = scale;
		}
		return true;
	}
	float start, stop, from, to;
};

class SetScale final: public Modifier
{
public:
	explicit SetScale(const Object& object)
	    : provider(object.String("Scale"))
	{
	}
	bool ModifyAtom(Effect& effect, Atom& atom, Collection::Slot& /*slot*/) const override
	{
		atom.ruleScale = effect.FloatProvider(provider, 1.0f);
		return true;
	}
	std::string provider;
};

class SetAtomAlpha final: public Modifier
{
public:
	explicit SetAtomAlpha(const Object& object)
	    : provider(object.String("Alpha"))
	{
	}
	bool ModifyAtom(Effect& effect, Atom& atom, Collection::Slot& /*slot*/) const override
	{
		atom.colour[3] = static_cast<uint8_t>(std::clamp(effect.FloatProvider(provider, 255.0f), 0.0f, 255.0f));
		return true;
	}
	std::string provider;
};

// ---- motion ----
/// UpdateRuleGravity
class Gravity final: public Modifier
{
public:
	explicit Gravity(const Object& object)
	    : gravity(object.Float("Gravity", 10.0f))
	    , maxSpeed(object.Float("MaxSpeed", 100.0f))
	    , damping(object.Bool("UseDamping", false) ? object.Float("Damping", 0.0f) : 0.0f)
	{
	}
	bool ModifyAtom(Effect& effect, Atom& atom, Collection::Slot& /*slot*/) const override
	{
		const float dt = effect.GetDt();
		atom.velocity *= 1.0f - dt * damping;
		atom.velocity.y -= std::clamp(atom.velocity.y + maxSpeed, 0.0f, 1.0f) * gravity * atom.gravity * dt;
		atom.position += atom.velocity * dt;
		return true;
	}
	float gravity, maxSpeed, damping;
};

class PositionFromVelocity final: public Modifier
{
public:
	bool ModifyAtom(Effect& effect, Atom& atom, Collection::Slot& /*slot*/) const override
	{
		atom.position += atom.velocity * effect.GetDt();
		return true;
	}
};

/// GustyWind
class GustyWind final: public Modifier
{
public:
	explicit GustyWind(const Object& object)
	    : frequency(object.Float("NoiseFreq", 1.0f))
	    , speed(object.Float("WindSpeed", 1.0f))
	    , damping(object.Float("Damping", 0.0f))
	    , simulate(object.Bool("SimWind", false))
	{
	}
	bool ModifyAtom(Effect& effect, Atom& atom, Collection::Slot& /*slot*/) const override
	{
		const glm::vec3 q = atom.position * frequency;
		// the lattice noise at (x, y, z) across and at (y, z, x) along z, nothing up
		const glm::vec3 wind = speed * glm::vec3(noise::ValueNoise3(q.x, q.y, q.z), 0.0f, noise::ValueNoise3(q.y, q.z, q.x));
		const float dt = effect.GetDt();
		atom.velocity += simulate ? (wind - atom.velocity) * damping * dt : wind * dt;
		atom.position += atom.velocity * dt;
		return true;
	}
	float frequency, speed, damping;
	bool simulate;
};

/// UpdateRuleRotatePrincipalAxis
class RotateAxis final: public Modifier
{
public:
	explicit RotateAxis(const Object& object)
	    : axis(std::clamp(object.Int("AxisChosen", 1), 0, 2))
	    , speed(object.Float("AngularVel", 0.0f))
	{
	}
	bool ModifyAtom(Effect& effect, Atom& atom, Collection::Slot& /*slot*/) const override
	{
		// a = dt x AngularVel; every row turned about the axis: Z (x, y) -> (c x + s y, c y - s x), Y (x, z) ->
		// (c x - s z, c z + s x), X (y, z) -> (c y + s z, c z - s y) = R_axis(-a) on the left. Z and Y round c to a
		// float and keep s in double precision; X keeps both in double precision
		const float a = effect.GetDt() * speed;
		if (axis == 0)
		{
			openblack::affine::TurnRows(atom.rotation, 0, a);
		}
		else
		{
			openblack::affine::TurnRows(atom.rotation, axis, static_cast<float>(std::cos(static_cast<double>(a))),
			                            std::sin(static_cast<double>(a)));
		}
		// (readout) OPENBLACK_ATOM_SPIN_TRACE=<part of an effect's file name>: each step's turn of that effect's spinning
		// atoms, where they are and how they turn (the first row of their matrix)
		static const char* const k_SpinTrace = std::getenv("OPENBLACK_ATOM_SPIN_TRACE");
		if (k_SpinTrace != nullptr && effect.GetFile().name.find(k_SpinTrace) != std::string::npos)
		{
			SPDLOG_LOGGER_INFO(
			    spdlog::get("game"),
			    "Atom spin: {} age {:.2f}, at ({:.2f}, {:.2f}, {:.2f}), falling {:.2f}, turned {:.3f} about axis "
			    "{}, first row ({:.3f}, {:.3f}, {:.3f})",
			    effect.GetFile().name, effect.GetAge(), atom.position.x, atom.position.y, atom.position.z, atom.velocity.y, a,
			    axis, atom.rotation[0].x, atom.rotation[0].y, atom.rotation[0].z);
		}
		return true;
	}
	int axis;
	float speed;
};

class FollowOrigin final: public Modifier
{
public:
	bool ModifyAtom(Effect& effect, Atom& atom, Collection::Slot& /*slot*/) const override
	{
		atom.position = atom.collection->hierarchy ? glm::vec3(0.0f) : effect.GetOrigin();
		return true;
	}
};

class FollowParent final: public Modifier
{
public:
	bool ModifyAtom(Effect& effect, Atom& atom, Collection::Slot& /*slot*/) const override
	{
		if (const auto* parent = atom.collection->parent; parent != nullptr)
		{
			// the parent's point in this collection's frame (the new-atom rule, see SpawnPosition)
			atom.position = effect.SpawnPosition(*atom.collection);
			atom.velocity = parent->velocity;
		}
		return true;
	}
};

/// ForceConstantHeight (aboveLand: Height above the land) and ForceConstantAltitude (Altitude above sea level): the atom's
/// world position given that height, then brought back into its collection's frame, so an atom in a hierarchy is held
/// there too. The land's height is the one at the map position of the atom's x and z
class ForceHeight final: public Modifier
{
public:
	ForceHeight(const Object& object, bool aboveLand)
	    : value(object.Float(aboveLand ? "Height" : "Altitude", 0.0f))
	    , aboveLand(aboveLand)
	{
	}
	bool ModifyAtom(Effect& effect, Atom& atom, Collection::Slot& /*slot*/) const override
	{
		auto global = effect.GlobalPosition(atom);
		float ground = 0.0f;
		if (aboveLand)
		{
			ground = openblack::map_coords::ToWorld(openblack::map_coords::FromMetres(glm::vec2(global.x, global.z))).y;
		}
		global.y = ground + value;
		atom.position = atom.collection != nullptr ? effect.GlobalToLocal(*atom.collection, global) : global;
		static const bool trace = openblack::debug_env::ParticleHeightTrace();
		if (trace && atom.data[this].x == 0.0f)
		{
			atom.data[this].x = 1.0f;
			if (auto log = spdlog::get("game"); log != nullptr)
			{
				log->info("PSys height: {} group {} held at y {:.3f} (land {:.3f})", effect.GetFile().name,
				          atom.collection != nullptr ? atom.collection->group : -1, global.y, ground);
			}
		}
		return true;
	}
	float value;
	bool aboveLand;
};

/// SphereSurfaceTracer: atoms moving over a sphere's surface (ThetaSpeed, PhiSpeed, SphereRadius,
/// ScaleSphereRadius, ScaleAlpha, ScaleX/Y/Z, Alpha, OrientToSurface)
class SphereSurfaceTracer final: public Modifier
{
public:
	explicit SphereSurfaceTracer(const Object& object)
	    : radius(object.Float("SphereRadius", 1.0f))
	    , radiusScale(object.String("ScaleSphereRadius"))
	    , alphaScale(object.String("ScaleAlpha"))
	    , alpha(object.Int("Alpha", 255))
	    , thetaSpeed(object.Float("ThetaSpeed", 1.0f))
	    , phiSpeed(object.Float("PhiSpeed", 1.0f))
	    , scale(object.Float("ScaleX", 1.0f), object.Float("ScaleY", 1.0f), object.Float("ScaleZ", 1.0f))
	    , orientToSurface(object.Bool("OrientToSurface", false))
	{
	}
	[[nodiscard]] RuleData SavedData() const override { return RuleData::SphereSurfaceTracer; }

	bool ModifyAtom(Effect& effect, Atom& atom, Collection::Slot& /*slot*/) const override
	{
		// The first time: three random angles in [0, 2 pi), the third not used here. The draws occur in this order, one
		// statement each, because the arguments of a call have no fixed order of evaluation. The atom keeps them as its
		// rule's data: the angles, then 1 once drawn
		auto& data = atom.data[this];
		atom.NoteDataMade(this);
		if (data.w == 0.0f)
		{
			data.x = effect.Random(2.0f * std::numbers::pi_v<float>);
			data.y = effect.Random(2.0f * std::numbers::pi_v<float>);
			data.z = effect.Random(2.0f * std::numbers::pi_v<float>);
			data.w = 1.0f;
		}
		const float age = effect.AtomAge(atom);
		const float twoPi = 2.0f * std::numbers::pi_v<float>;
		const float th = std::fmod(age * thetaSpeed + data.x, twoPi);
		const float ph = std::fmod(age * phiSpeed + data.y, twoPi);
		const float r = radius * effect.FloatProvider(radiusScale, 1.0f);
		glm::vec3 p =
		    r * glm::vec3(scale.x * std::cos(th) * std::cos(ph), scale.y * std::sin(ph), scale.z * std::sin(th) * std::cos(ph));
		if (!atom.collection->hierarchy)
		{
			p += effect.SpawnPosition(*atom.collection); // + the parent's position (the collection's frame is the world)
		}
		atom.velocity = (p - atom.position) / std::max(effect.GetDt(), 1e-4f);
		atom.position = p;
		// the alpha byte: Alpha x ScaleAlpha (clamped 0..255), or Alpha
		const float a = alphaScale.empty()
		                    ? static_cast<float>(alpha)
		                    : std::clamp(static_cast<float>(alpha) * effect.FloatProvider(alphaScale, 1.0f), 0.0f, 255.0f);
		atom.colour[3] = static_cast<uint8_t>(static_cast<int>(a) & 0xFF);
		// OrientToSurface (set by the defensive sphere in the hand and on its holder): each patch faces out of
		// the sphere at its (theta, phi), so the 15 MSH_S_SPELLBALLSURFACE02 patches tile one ball instead of all
		// keeping the same orientation. A Z turn by pi/2 - phi: rows (ca, -sa, 0), (sa, ca, 0), (0, 0, 1) (the cos and
		// sin rounded to floats); then every row's (x, z) -> (c x - s z, c z + s x) with c = cos theta, s = sin theta
		// (also rounded to floats)
		if (orientToSurface)
		{
			const float angle = std::numbers::pi_v<float> * 0.5f - ph;
			const auto ca = static_cast<float>(std::cos(static_cast<double>(angle)));
			const auto sa = static_cast<float>(std::sin(static_cast<double>(angle)));
			atom.rotation = glm::mat3(glm::vec3(ca, -sa, 0.0f), glm::vec3(sa, ca, 0.0f), glm::vec3(0.0f, 0.0f, 1.0f));
			const auto c = static_cast<float>(std::cos(static_cast<double>(th)));
			const auto s = static_cast<float>(std::sin(static_cast<double>(th)));
			openblack::affine::TurnRows(atom.rotation, 1, static_cast<double>(c), static_cast<double>(s));
		}
		return true;
	}
	float radius;
	std::string radiusScale;
	std::string alphaScale;
	int alpha;
	float thetaSpeed, phiSpeed;
	glm::vec3 scale;
	bool orientToSurface;
};

/// The random-angle orient rule: a fixed yaw per atom (RandomAngle, DefaultAngle)
class RandomAngle final: public Modifier
{
public:
	explicit RandomAngle(const Object& object)
	    : angle(object.Float("DefaultAngle", 0.0f))
	    , range(object.Float("RandomAngle", 0.0f))
	{
	}
	bool ModifyAtom(Effect& effect, Atom& atom, Collection::Slot& /*slot*/) const override
	{
		auto& data = atom.data[this];
		if (data.x == 0.0f)
		{
			// the atom data's first flag: yaw = (1 - random(2)) RandomAngle + DefaultAngle
			data.x = 1.0f;
			data.y = (1.0f - effect.Random(2.0f)) * range + angle;
		}
		// the yaw is set again every time
		atom.rotation = openblack::affine::AngleY(data.y);
		return true;
	}
	float angle, range;
};

/// A class the port doesn't run yet: attached so group logic stays the same, but it does nothing
class Unsupported final: public Modifier
{
public:
	[[nodiscard]] bool Unported() const override { return true; }
};

std::unique_ptr<Modifier> MakeModifier(const Object& object)
{
	const auto& c = object.className;
	std::unique_ptr<Modifier> m;
	if (const auto factory = FindModifierFactory(c))
	{
		m = factory(object);
	}
	else if (object.properties.contains("Group"))
	{
		if (openblack::log_once::First("game/psys-not-ported/" + c))
		{
			SPDLOG_LOGGER_INFO(spdlog::get("game"), "PSys: {} is not ported yet (no effect)", c);
		}
		m = std::make_unique<Unsupported>();
	}
	if (m)
	{
		m->group = object.Int("Group", -1);
		m->removeOnCloseDown = object.Bool("RemoveOnCloseDown", false);
		m->condition = object.String("Condition");
	}
	return m;
}

std::unique_ptr<Creator> MakeCreator(const Object& object)
{
	const auto& c = object.className;
	// a registered creator first: ParticleMeshCreatorAnimTextured (the water's rain cone) does not end in "Creator"
	if (const auto factory = FindCreatorFactory(c))
	{
		return factory(object);
	}
	if (!c.starts_with("Particle") || !c.ends_with("Creator"))
	{
		return nullptr;
	}
	auto creator = std::make_unique<Creator>();
	ReadCreatorProperties(object, *creator);
	return creator;
}
} // namespace

std::optional<openblack::particles::fade_out::AtomData> openblack::particles::fade_out::DataOf(const Atom& atom,
                                                                                               const Modifier& rule)
{
	const auto found = atom.data.find(&rule);
	if (dynamic_cast<const FadeOutOnceConditionTrue*>(&rule) == nullptr || found == atom.data.end() ||
	    std::ranges::find(atom.dataMade, &rule) == atom.dataMade.end())
	{
		return std::nullopt;
	}
	const auto& data = found->second;
	return AtomData {.conditionMet = data.x != 0.0f, .startTime = data.y, .startAlpha = data.z, .startScale = data.w};
}

bool openblack::particles::fade_out::RestoreData(Atom& atom, const Modifier& rule, const AtomData& data)
{
	if (dynamic_cast<const FadeOutOnceConditionTrue*>(&rule) == nullptr)
	{
		return false;
	}
	atom.data[&rule] = glm::vec4(data.conditionMet ? 1.0f : 0.0f, data.startTime, data.startAlpha, data.startScale);
	atom.NoteDataMade(&rule);
	return true;
}

std::string openblack::particles::TextureBaseName(std::string path)
{
	std::replace(path.begin(), path.end(), '\\', '/');
	if (const auto slash = path.find_last_of('/'); slash != std::string::npos)
	{
		path = path.substr(slash + 1);
	}
	if (const auto dot = path.find_last_of('.'); dot != std::string::npos)
	{
		path = path.substr(0, dot);
	}
	// Data\Textures once, lower case -> the real stem, so that the spell files' spelling always finds the texture
	const auto& stems = TextureStems();
	const auto it = stems.find(string_utils::LowerCase(path));
	return it != stems.end() ? it->second : path;
}

std::shared_ptr<openblack::particles::TextureStemMap> openblack::particles::ReadTextureStems()
{
	auto stems = std::make_shared<TextureStemMap>();
	auto& fileSystem = Locator::filesystem::value();
	const auto textures = fileSystem.GetPath<filesystem::Path::Textures>();
	fileSystem.Iterate(textures, false, [&stems](const std::filesystem::path& file) {
		if (string_utils::LowerCase(file.extension().string()) == ".raw")
		{
			const auto stem = file.stem().string();
			stems->insert_or_assign(string_utils::LowerCase(stem), stem);
		}
	});
	return stems;
}

const openblack::particles::TextureStemMap& openblack::particles::TextureStems()
{
	// without a file system (some unit tests) the table is empty
	static const TextureStemMap k_Empty;
	if (!Locator::filesystem::has_value() || !Locator::resources::has_value())
	{
		return k_Empty;
	}
	auto& tables = Locator::resources::value().GetTextureStems();
	const auto id = entt::hashed_string("psys/texture-stems").value();
	if (!tables.Contains(id))
	{
		tables.Load(id, resources::TextureStemsLoader::FromDiskTag {});
	}
	return *tables.Handle(id);
}

void openblack::particles::ReadCreatorProperties(const Object& object, Creator& creator)
{
	const auto& c = object.className;
	creator.className = c;
	creator.kind = c == "ParticleSpriteCreator"  ? Creator::Kind::Sprite
	               : c == "ParticlePointCreator" ? Creator::Kind::Point
	                                             : Creator::Kind::Other;
	creator.r = static_cast<uint8_t>(object.Int("ColorR", 255));
	creator.g = static_cast<uint8_t>(object.Int("ColorG", 255));
	creator.b = static_cast<uint8_t>(object.Int("ColorB", 255));
	creator.a = static_cast<uint8_t>(object.Int("ColorA", 255));
	creator.specR = object.Int("SpecColorR", 0); // 0 by default
	creator.specG = object.Int("SpecColorG", 0);
	creator.specB = object.Int("SpecColorB", 0);
	creator.usePlayerColour = object.Bool("UsePlayerColor", false);
	creator.usePlayerColourBlend = object.Float("UsePlayerColorBlend", 1.0f);
	creator.initialScale = object.Float("InitialScale", 1.0f);
	creator.randomiseScale = object.Bool("RandomiseScale", false);
	creator.loopAnim = object.Bool("LoopAnim", true);
	if (creator.kind == Creator::Kind::Sprite)
	{
		creator.texture = TextureBaseName(object.String("TextureFileName"));
		creator.fileOffset = object.Int("FileOffset", 0);
		creator.spritesPerRow = std::max(1, object.Int("NumSpritesPerRow", 8));
		creator.numFrames = std::max(1, object.Int("NumFrames", 1));
		creator.initFrame = object.Int("InitFrame", 0);
		creator.randomiseInitFrame = object.Bool("RandomiseInitFrame", false);
		creator.randomiseFrameDirection = object.Bool("RandomiseFrameDirection", false);
		creator.frameRate = object.Float("FrameRate", 1.0f);
		creator.playAnim = object.Bool("PlayAnim", false);
		creator.additive = object.Bool("UseAdditiveAlpha", true);
		creator.writeDepth = object.Bool("MaterialUpdateZBuffer", false);
		creator.scaleAlpha = object.Int("ScaleAlpha", 255);
		creator.stretch = object.Float("StretchVertically", 1.0f);
		creator.horizontal = object.Bool("SetHorozontal", false);
		creator.centreAtBase = object.Bool("CentreAtBase", false);
		creator.ignoreRotation = object.Bool("IgnoreRotation", false);
		creator.useLandscapeColour = object.Bool("UseLandscapeColor", false);
		creator.originX = object.Float("SpriteOriginX", 0.0f);
		creator.originY = object.Float("SpriteOriginY", 0.0f);
	}
}

std::optional<sphere_angles::AtomData> sphere_angles::SphereTracerOf(const Atom& atom, const Modifier& rule)
{
	if (dynamic_cast<const SphereSurfaceTracer*>(&rule) == nullptr)
	{
		return std::nullopt;
	}
	const auto found = atom.data.find(&rule);
	if (found == atom.data.end())
	{
		return std::nullopt;
	}
	const auto& kept = found->second;
	return AtomData {.first = kept.w == 0.0f, .theta = kept.x, .phi = kept.y, .psi = kept.z};
}

bool sphere_angles::RestoreSphereTracer(Atom& atom, const Modifier& rule, const AtomData& data)
{
	if (dynamic_cast<const SphereSurfaceTracer*>(&rule) == nullptr)
	{
		return false;
	}
	atom.data.insert_or_assign(&rule, glm::vec4(data.theta, data.phi, data.psi, data.first ? 0.0f : 1.0f));
	atom.NoteDataMade(&rule);
	return true;
}

void openblack::particles::RegisterCoreModifiers()
{
	const ModifierFactory simple = [](const Object& o) -> std::unique_ptr<Modifier> {
		return std::make_unique<Emitter>(o, Emitter::Shape::Simple);
	};
	const ModifierFactory disk = [](const Object& o) -> std::unique_ptr<Modifier> {
		return std::make_unique<Emitter>(o, Emitter::Shape::Disk);
	};
	const ModifierFactory spreadingDisk = [](const Object& o) -> std::unique_ptr<Modifier> {
		return std::make_unique<Emitter>(o, Emitter::Shape::SpreadingDisk);
	};
	const ModifierFactory conical = [](const Object& o) -> std::unique_ptr<Modifier> {
		return std::make_unique<Emitter>(o, Emitter::Shape::Conical);
	};
	const ModifierFactory height = [](const Object& o) -> std::unique_ptr<Modifier> {
		return std::make_unique<ForceHeight>(o, true);
	};
	const ModifierFactory altitude = [](const Object& o) -> std::unique_ptr<Modifier> {
		return std::make_unique<ForceHeight>(o, false);
	};
	RegisterModifier("CreateRuleAnAtom", MakeModifierOf<CreateRuleAnAtom>);
	RegisterModifier("CreateRuleSphere", MakeModifierOf<CreateRuleSphere>);
	RegisterModifier("EmitterRuleSimple", simple);
	RegisterModifier("DiskEmitter", disk);
	RegisterModifier("SpreadingDiskEmitter", spreadingDisk);
	RegisterModifier("EmitterRuleConical", conical);
	RegisterModifier("UR_WillowWisp", MakeModifierOf<WillowWisp>);
	RegisterModifier("RemoveRuleOldAgeOnly", MakeModifierOf<RemoveOldAge>);
	RegisterModifier("RemoveRuleAfterCloseDown", MakeModifierOf<RemoveAfterCloseDown>);
	RegisterModifier("RemoveRuleAfterConditionTrue", MakeModifierOf<RemoveAfterConditionTrue>);
	RegisterModifier("RemoveRuleProb", MakeModifierOf<RemoveProb>);
	RegisterModifier("LandscapeCollide", MakeModifierOf<LandscapeCollide>);
	RegisterModifier("AR_FadeAlpha", MakeModifierOf<FadeAlpha>);
	RegisterModifier("AR_FadeCollectionAlpha", MakeModifierOf<FadeCollectionAlpha>);
	RegisterModifier("AR_FadeOutOnceConditionTrue", MakeModifierOf<FadeOutOnceConditionTrue>);
	RegisterModifier("UR_ChangeScale", MakeModifierOf<ChangeScale>);
	RegisterModifier("SetScale", MakeModifierOf<SetScale>);
	RegisterModifier("SetAtomAlpha", MakeModifierOf<SetAtomAlpha>);
	RegisterModifier("UpdateRuleGravity", MakeModifierOf<Gravity>);
	RegisterModifier("UR_UpdatePosnFromVelocity", MakeModifierOf<PositionFromVelocity>);
	RegisterModifier("UR_GustyWind", MakeModifierOf<GustyWind>);
	RegisterModifier("UpdateRuleRotatePrincipalAxis", MakeModifierOf<RotateAxis>);
	RegisterModifier("FollowOrigin", MakeModifierOf<FollowOrigin>);
	RegisterModifier("UR_FollowParent", MakeModifierOf<FollowParent>);
	RegisterModifier("ForceConstantHeight", height);
	RegisterModifier("ForceConstantAltitude", altitude);
	RegisterModifier("UR_SphereSurfaceTracer", MakeModifierOf<SphereSurfaceTracer>);
	RegisterModifier("UR_OrientSpriteWithRandomAngle", MakeModifierOf<RandomAngle>);
	// Explosion is Rules/Explosion.cpp's (RegisterExplosionRules; its water rings are ParticleWaterRings'). The
	// UpdateRuleGravityWithFloor of the water work is merged into the fireball one (Rules/Fireball.cpp, which registers it)
}

bool Modifier::ModifyCollection(Effect& effect, Collection& collection, Collection::Slot& slot) const
{
	// each atom whose atom-level condition holds
	std::erase_if(collection.atoms, [&](const std::unique_ptr<Atom>& atom) {
		if (!effect.ConditionForAtom(condition, *atom))
		{
			return false;
		}
		if (ModifyAtom(effect, *atom, slot))
		{
			return false;
		}
		effect.NotifyAtomRemoved(*atom);
		return true;
	});
	return true;
}

Effect::Effect(std::shared_ptr<const File> file, glm::vec3 origin, float magnitude, game_random::particles::NetGameType type)
    : _file(std::move(file))
    , _origin(origin)
    , _magnitude(magnitude)
    , _netType(type)
{
	const auto hierarchies = _file->header.IntArray("Hierarchies");
	for (size_t g = 0; g < _hierarchies.size() && g < hierarchies.size(); ++g)
	{
		_hierarchies[g] = hierarchies[g] != 0;
	}
	_deleteOnCloseDown = _file->header.Bool("DeleteOnCloseDown", true);
	_maxSpellAge = _file->header.Float("MaxSpellAge", -1.0f);
	for (size_t index = 0; index < _file->objects.size(); ++index)
	{
		const auto& object = _file->objects[index];
		if (auto creator = MakeCreator(object))
		{
			creator->fileIndex = static_cast<uint32_t>(index);
			_creators.insert_or_assign(object.name, std::move(creator));
			continue;
		}
		if (auto modifier = MakeModifier(object); modifier && modifier->group >= 0 && modifier->group < 25)
		{
			modifier->fileIndex = static_cast<uint32_t>(index);
			if (modifier->Unported() && std::ranges::find(_unported, object.className) == _unported.end())
			{
				_unported.push_back(object.className);
			}
			_groups[static_cast<size_t>(modifier->group)].push_back(modifier.get());
			_modifiers.push_back(std::move(modifier));
		}
	}
	// the initially created groups at the origin
	const auto initially = _file->header.IntArray("InitiallyCreated");
	for (size_t g = 0; g < initially.size() && g < 25; ++g)
	{
		if (initially[g] != 0)
		{
			CreateCollection(static_cast<int>(g), nullptr, _roots);
		}
	}
}

Effect::~Effect()
{
	// the collections' data go with the effect: AddDefensiveSphere's defensive sphere
	shields::RemoveAllOf(this); // Rules/Shield.cpp
	// every atom left goes with the effect, right after this
	for (const auto& root : _roots)
	{
		for (const auto& atom : root->atoms)
		{
			NotifyAtomRemoved(*atom);
		}
	}
}

void Effect::SetSink(SpellSink* sink)
{
	_sink = sink;
	if (_sink != nullptr)
	{
		// the effect tells its spell it started (the base spell ignores type 1)
		const SpellEventInfo event {.type = SpellEventInfo::Type::Started, .position = _origin};
		SendSpellEvent(event);
	}
}

int Effect::SendSpellEvent(const SpellEventInfo& event) const
{
	return _sink != nullptr ? _sink->SpellEvent(event) : 0;
}

float Effect::Random(float max, std::source_location where)
{
	// the stream Step set for the step running now (Step's scope)
	return game_random::particles::FloatRand(max, where);
}

float Effect::Random(float a, float b, std::source_location where)
{
	return game_random::particles::FloatRand(a, b, where);
}

int32_t Effect::Rand(int32_t n, std::source_location where)
{
	return game_random::particles::Rand(n, where);
}

glm::vec3 Effect::RandomInBall(std::source_location where)
{
	return game_random::particles::RandR3(where);
}

float Effect::FloatProvider(const std::string& name, float fallback) const
{
	const auto it = _floatValues.find(name);
	return it == _floatValues.end() ? fallback : it->second;
}

bool Effect::ConditionForCollection(const std::string& name, const Collection& collection) const
{
	const auto* object = _file->Find(name);
	if (object == nullptr)
	{
		return true;
	}
	const auto& c = object->className;
	bool result = true;
	if (c == "EventConditionTrueOnCloseDown")
	{
		result = _closing;
	}
	else if (c == "EventConditionCollectionDelay")
	{
		result = CollectionAge(collection) > object->Float("DelayTime", 0.0f);
	}
	else if (c == "EventConditionCollectionLimitedTime")
	{
		const float t = CollectionAge(collection);
		result = t >= object->Float("StartTime", 0.0f) && t < object->Float("StopTime", 0.0f);
	}
	else if (c == "EventConditionTrueWhenEnabled")
	{
		result = _info.enabled; // the process info's enabled flag
	}
	else if (const auto test = FindCondition(c); test != nullptr)
	{
		result = test(*this, *object, nullptr, collection);
	}
	else
	{
		return true; // atom-level condition, tested per atom
	}
	return result != object->Bool("InvertResponse", false);
}

bool Effect::ConditionForAtom(const std::string& name, const Atom& atom) const
{
	const auto* object = _file->Find(name);
	if (object == nullptr)
	{
		return true;
	}
	const auto& c = object->className;
	bool result = true;
	if (c == "EventConditionAtomDelay")
	{
		result = AtomAge(atom) > object->Float("DelayTime", 0.0f);
	}
	else if (c == "EventConditionAtomLimitedTime")
	{
		const float t = AtomAge(atom);
		result = t >= object->Float("StartTime", 0.0f) && t < object->Float("StopTime", 0.0f);
	}
	else if (c == "EventConditionAtomInUse")
	{
		result = atom.visible;
	}
	else if (c == "EventConditionAtomBelowSpeed")
	{
		result = glm::length(atom.velocity) < object->Float("CutOffSpeed", 0.0f);
	}
	else if (c == "EventConditionAtomBelowHeight")
	{
		const auto p = GlobalPosition(atom);
		const float ground =
		    Locator::terrainSystem::has_value() ? Locator::terrainSystem::value().GetHeightAt(glm::vec2(p.x, p.z)) : 0.0f;
		result = p.y - ground < object->Float("CutOffHeight", 0.0f);
	}
	else if (c == "EC_AtomAlphaAbove")
	{
		result = static_cast<int>(atom.colour[3]) > object->Int("AlphaValue", 0); // alpha > AlphaValue
	}
	else if (const auto test = FindCondition(c); test != nullptr)
	{
		result = test(*this, *object, &atom, *atom.collection);
	}
	else
	{
		return ConditionForCollection(name, *atom.collection);
	}
	return result != object->Bool("InvertResponse", false);
}

const Creator* Effect::FindCreator(const std::string& name) const
{
	const auto it = _creators.find(name);
	return it == _creators.end() ? nullptr : it->second.get();
}

glm::vec3 Effect::GlobalPosition(const Atom& atom) const
{
	return atom.collection != nullptr ? LocalToGlobal(*atom.collection, atom.position) : atom.position;
}

glm::vec3 Effect::FrameScale(const Atom& atom)
{
	// the rotation rows x baseScale x ruleScale, the Y row also x the stretch
	const float s = atom.baseScale * atom.ruleScale;
	return {s, s * atom.stretch, s};
}

glm::vec3 Effect::LocalToGlobal(const Collection& collection, const glm::vec3& local) const
{
	// nothing for a collection outside a hierarchy; else the hierarchy's frame, the product of the local matrices of
	// every ancestor atom whose group is flagged in Hierarchies (the others add nothing)
	glm::vec3 p = local;
	if (!collection.hierarchy)
	{
		return p;
	}
	for (const Atom* a = collection.parent; a != nullptr && a->collection != nullptr; a = a->collection->parent)
	{
		if (_hierarchies[static_cast<size_t>(a->collection->group)])
		{
			p = a->position + a->rotation * (FrameScale(*a) * p);
		}
	}
	return p;
}

glm::vec3 Effect::GlobalToLocal(const Collection& collection, const glm::vec3& global) const
{
	// the inverse of LocalToGlobal's frame (outermost first)
	if (!collection.hierarchy)
	{
		return global;
	}
	std::vector<const Atom*> frames;
	for (const Atom* a = collection.parent; a != nullptr && a->collection != nullptr; a = a->collection->parent)
	{
		if (_hierarchies[static_cast<size_t>(a->collection->group)])
		{
			frames.push_back(a);
		}
	}
	glm::vec3 p = global;
	for (auto it = frames.rbegin(); it != frames.rend(); ++it)
	{
		const auto s = FrameScale(**it);
		p = glm::inverse((*it)->rotation) * (p - (*it)->position);
		p = glm::vec3(s.x != 0.0f ? p.x / s.x : 0.0f, s.y != 0.0f ? p.y / s.y : 0.0f, s.z != 0.0f ? p.z / s.z : 0.0f);
	}
	return p;
}

glm::vec3 Effect::SpawnPosition(const Collection& collection) const
{
	// no parent -> the origin; a parent whose group is flagged -> 0 (the collection is in its frame); else the parent's
	// position, in the same frame as this collection
	if (collection.parent == nullptr)
	{
		return _origin;
	}
	const auto* parentCollection = collection.parent->collection;
	if (parentCollection != nullptr && _hierarchies[static_cast<size_t>(parentCollection->group)])
	{
		return glm::vec3(0.0f);
	}
	return collection.parent->position;
}

void Effect::AddSubCollections(Atom& atom, const std::vector<int>& groups)
{
	for (const int group : groups)
	{
		if (group >= 0 && group < 25)
		{
			CreateCollection(group, &atom, atom.subCollections);
		}
	}
}

Atom* Effect::NewAtomInGroup(int group, const Creator* creator)
{
	for (const auto& root : _roots)
	{
		if (root->group == group)
		{
			return &NewAtom(*root, creator, {});
		}
	}
	return nullptr;
}

void Effect::MoveToBaseGroup(Collection& from, const Atom& atom, int group)
{
	// the first root collection of the group gets the atom, unlinked from its own and linked at the head of that one
	// (the order of a collection's atoms does not change what the rules do to each one)
	const auto it = std::find_if(from.atoms.begin(), from.atoms.end(), [&](const auto& a) { return a.get() == &atom; });
	if (it == from.atoms.end())
	{
		return;
	}
	auto moved = std::move(*it);
	from.atoms.erase(it);
	for (const auto& root : _roots)
	{
		if (root->group == group && root.get() != &from)
		{
			moved->collection = root.get();
			LinkMoved(*root, std::move(moved));
			return;
		}
	}
	// no root collection of that group: see the header (the atom goes)
	NotifyAtomRemoved(*moved);
}

void Effect::NotifyAtomRemoved(Atom& atom)
{
	if (atom.creator != nullptr)
	{
		atom.creator->AtomRemoved(*this, atom);
	}
	// its sub-collections' atoms go with it
	for (const auto& sub : atom.subCollections)
	{
		for (const auto& child : sub->atoms)
		{
			NotifyAtomRemoved(*child);
		}
	}
}

int Atom::DrawnFrame(float t) const
{
	if (creator == nullptr)
	{
		return 0;
	}
	const float lerped = graphics::frame_anim::ParticleFrameLerp(previous.frame, current.frame, t, creator->loopAnim);
	return graphics::frame_anim::ParticleFrameIndex(lerped, creator->FramesPerAtom(), creator->loopAnim);
}

int32_t Atom::DrawnClipMs(int32_t clipMs, float t) const
{
	return AnimCycleTime(clipMs, DrawnFrame(t));
}

bool openblack::particles::EmitsSeveralAStep(EmitterShape shape, bool allowMultipleEmits)
{
	// EmitterRuleSimple / DiskEmitter make one atom per step; Conical loops with AllowMultipleEmits and
	// SpreadingDiskEmitter always loops
	return (allowMultipleEmits && shape == EmitterShape::Conical) || shape == EmitterShape::SpreadingDisk;
}

std::array<uint8_t, 4> openblack::particles::TintWithPlayerColour(std::array<uint8_t, 4> rgba, uint32_t playerArgb, float blend)
{
	uint32_t pc = playerArgb | 0xFF000000u;
	if (pc == 0xFF000000u)
	{
		pc = 0xFFFFFFFFu; // the neutral player's black becomes white
	}
	if (blend != 1.0f)
	{
		// the (c - 255) x b products are signed, shifted and masked to a byte
		const int b = static_cast<int>(blend * 255.0f) & 0xFF;
		const auto towardsWhite = [b](uint32_t c) {
			return static_cast<uint32_t>((255 + ((static_cast<int>(c) - 255) * b >> 8)) & 0xFF);
		};
		pc = (pc & 0xFF000000u) | (towardsWhite((pc >> 16) & 0xFF) << 16) | (towardsWhite((pc >> 8) & 0xFF) << 8) |
		     towardsWhite(pc & 0xFF);
	}
	// each byte of the colour x the same byte of pc >> 8
	return {static_cast<uint8_t>(rgba[0] * ((pc >> 16) & 0xFF) >> 8), static_cast<uint8_t>(rgba[1] * ((pc >> 8) & 0xFF) >> 8),
	        static_cast<uint8_t>(rgba[2] * (pc & 0xFF) >> 8), static_cast<uint8_t>(rgba[3] * (pc >> 24) >> 8)};
}

Atom& Effect::NewAtom(Collection& collection, const Creator* creator, const std::vector<int>& nextGroups)
{
	if (creator != nullptr)
	{
		creator = creator->Resolve(*this);
	}
	auto atom = std::make_unique<Atom>();
	atom->collection = &collection;
	atom->creator = creator;
	atom->birth = _age;
	atom->position = SpawnPosition(collection);
	// the atom's own random byte
	atom->random = static_cast<uint32_t>(Rand(0x100));
	if (creator != nullptr)
	{
		atom->colour = {creator->r, creator->g, creator->b, creator->a};
		if (creator->usePlayerColour && _player >= 0)
		{
			atom->colour = TintWithPlayerColour(atom->colour, surf_revol::PlayerColour(_player), creator->usePlayerColourBlend);
		}
		// ((R << 8 | G) << 8) | B, alpha 0
		atom->specular = ((static_cast<uint32_t>(creator->specR) << 8u | static_cast<uint32_t>(creator->specG)) << 8u) |
		                 static_cast<uint32_t>(creator->specB);
		// the scale is InitialScale; only the sprite creator draws a random one (RandomiseScale ? (random(0.7) + 0.3) x
		// InitialScale): the other creators do not (the mist and the animated meshes draw their own in InitAtom)
		atom->baseScale = creator->initialScale;
		if (creator->kind == Creator::Kind::Sprite && creator->randomiseScale)
		{
			float scale = Random(0.7f);
			scale = scale + 0.3f;
			atom->baseScale = scale * creator->initialScale;
		}
		atom->stretch = creator->stretch;
		if (creator->kind == Creator::Kind::Sprite)
		{
			// RandomiseInitFrame ? random(NumFrames) : InitFrame. The original's random yaw here never runs: its flag
			// is never set by any property
			atom->frame = creator->randomiseInitFrame ? static_cast<float>(Rand(creator->numFrames))
			                                          : static_cast<float>(creator->initFrame);
			atom->frameRate = creator->frameRate;
			atom->playAnim = creator->playAnim;
			// RandomiseFrameDirection: a random byte above 0x80 reverses the rate
			if (creator->randomiseFrameDirection && Rand(0x100) > 0x80)
			{
				atom->frameRate = -atom->frameRate;
			}
		}
		creator->InitAtom(*this, *atom);
		// a chain joint takes the next joint of its collection's chain, made zero
		if (creator->kind == Creator::Kind::Chain)
		{
			atom->chainJoint = static_cast<int>(collection.chainJoints.size());
			collection.chainJoints.emplace_back();
			if (collection.chainCreator == nullptr)
			{
				collection.chainCreator = creator;
			}
		}
	}
	auto& result = *atom;
	atom->linked = ++_links;
	collection.atoms.push_back(std::move(atom));
	for (const int group : nextGroups)
	{
		if (group >= 0 && group < 25)
		{
			CreateCollection(group, &result, result.subCollections);
		}
	}
	return result;
}

void Effect::Restore(const SavedState& state, std::vector<std::unique_ptr<Collection>> roots)
{
	_origin = state.origin;
	_magnitude = state.magnitude;
	_age = state.age;
	_closeAge = state.closeAge;
	_closing = state.closing;
	_globalAlpha = state.globalAlpha;
	_direction = state.direction;
	_info = state.info;
	_player = state.player;
	_atomCount = state.atomCount;
	_targets = state.targets;
	_roots = std::move(roots);
	// a loaded effect was processed already: its next process steps once
	_firstProcess = false;
}

std::unique_ptr<Collection> Effect::NewCollection(int group, Atom* parent) const
{
	auto collection = std::make_unique<Collection>();
	collection->group = group;
	collection->parent = parent;
	collection->birth = _age;
	collection->hierarchy = parent != nullptr && parent->collection != nullptr &&
	                        (_hierarchies[static_cast<size_t>(parent->collection->group)] || parent->collection->hierarchy);
	if (group >= 0 && static_cast<size_t>(group) < _groups.size())
	{
		for (const auto* modifier : _groups[static_cast<size_t>(group)])
		{
			collection->modifiers.push_back({modifier});
		}
	}
	return collection;
}

const Modifier* Effect::ModifierAtFileIndex(uint32_t index) const
{
	const auto found = std::ranges::find(_modifiers, index, [](const auto& modifier) { return modifier->fileIndex; });
	return found != _modifiers.end() ? found->get() : nullptr;
}

const Creator* Effect::CreatorAtFileIndex(uint32_t index) const
{
	if (index >= _file->objects.size())
	{
		return nullptr;
	}
	return FindCreator(_file->objects[index].name);
}

const Creator* Effect::PointCreatorOf(int group) const
{
	const Creator* found = nullptr;
	for (const auto& object : _file->objects)
	{
		if (object.Int("Group", -1) != group)
		{
			continue;
		}
		const auto* creator = FindCreator(object.String("PCreator"));
		if (creator == nullptr || creator->kind != Creator::Kind::Point)
		{
			continue;
		}
		if (found != nullptr && found != creator)
		{
			return nullptr;
		}
		found = creator;
	}
	return found;
}

void Effect::CreateCollection(int group, Atom* parent, std::vector<std::unique_ptr<Collection>>& into)
{
	auto collection = std::make_unique<Collection>();
	collection->group = group;
	collection->parent = parent;
	collection->birth = _age;
	// in a hierarchy when any ancestor collection's group is flagged (walking up the parents), not only the parent's
	collection->hierarchy =
	    parent != nullptr && (_hierarchies[static_cast<size_t>(parent->collection->group)] || parent->collection->hierarchy);
	for (const auto* modifier : _groups[static_cast<size_t>(group)])
	{
		collection->modifiers.push_back({modifier});
	}
	into.push_back(std::move(collection));
}

void Effect::UpdateCollection(Collection& collection)
{
	for (auto& slot : collection.modifiers)
	{
		if (!slot.attached)
		{
			continue;
		}
		if (_closing && slot.modifier->removeOnCloseDown)
		{
			slot.attached = false;
			continue;
		}
		if (!ConditionForCollection(slot.modifier->condition, collection))
		{
			continue;
		}
		if (!slot.modifier->ModifyCollection(*this, collection, slot))
		{
			slot.attached = false;
		}
	}
	// by index: a sub-collection's rule may add a sibling to the atom it hangs from (CloudGather's AddSubCollection
	// of the tornado group on its core), first updated on the next step (WalkSubCollections). One moved onto an atom
	// whose walk is still to come is updated there, as in the game
	for (size_t a = 0; a < collection.atoms.size(); ++a)
	{
		WalkSubCollections(collection.atoms[a]->subCollections, [this](Collection& sub) { UpdateCollection(sub); });
	}
}

void Effect::PostUpdate(Collection& collection, const glm::vec3& parentPosition, const glm::mat3& parentRotation,
                        const glm::vec3& parentScale, const saved_draw::SavedDraw* savedFrame)
{
	// parentPosition / Rotation / Scale: the frame of a collection in a hierarchy (LocalToGlobal), the drawn matrix of
	// the nearest ancestor atom whose group is flagged; the scale also scales the atoms drawn in it
	const bool flagged = _hierarchies[static_cast<size_t>(collection.group)];
	for (auto& atom : collection.atoms)
	{
		atom->previous = atom->current;
		auto& draw = atom->current;
		draw.rotation = collection.hierarchy ? parentRotation * atom->rotation : atom->rotation;
		draw.position =
		    collection.hierarchy ? parentPosition + parentRotation * (parentScale * atom->position) : atom->position;
		// (approximate) the drawn size takes the parents' scale from x only: a Y stretch of theirs does not reach it
		draw.scale = atom->baseScale * atom->ruleScale * (collection.hierarchy ? parentScale.x : 1.0f);
		draw.stretch = atom->stretch;
		draw.alpha = static_cast<float>(atom->colour[3]) * collection.alpha / 255.0f;
		// frame_anim::ParticleFrameAdvance: previous = current; with PlayAnim, current += dt x rate and both
		// are kept in [0, 2N)
		float previousFrame = atom->frame;
		graphics::frame_anim::ParticleFrameAdvance(previousFrame, atom->frame, _dt, atom->frameRate,
		                                           atom->creator != nullptr ? atom->creator->FramesPerAtom() : 0,
		                                           atom->playAnim);
		atom->previous.frame = previousFrame;
		draw.frame = atom->frame;
		if (!atom->drawn)
		{
			atom->previous = draw;
			atom->drawn = true;
		}
		atom->steps = static_cast<uint8_t>(std::min(atom->steps + 1, 2));
		// the drawn matrix as the original keeps it, for a save: this step's moves to the last one, then this one is
		// taken through the frame passed down (savedFrame); after the first step the last one is this one too. The
		// collection's alpha is a byte there
		atom->savedDraw[0] = atom->savedDraw[1];
		atom->savedDraw[1] =
		    saved_draw::Step(saved_draw::Local(atom->rotation, atom->baseScale, atom->ruleScale, atom->stretch, atom->position),
		                     savedFrame, atom->colour[3], static_cast<uint8_t>(std::clamp(collection.alpha, 0.0f, 255.0f)));
		if (atom->steps == 1)
		{
			atom->savedDraw[0] = atom->savedDraw[1];
		}
		// a flagged atom is the frame of its sub-collections; the others pass their own frame down
		const glm::vec3 subScale =
		    flagged ? FrameScale(*atom) * (collection.hierarchy ? parentScale : glm::vec3(1.0f)) : parentScale;
		for (auto& sub : atom->subCollections)
		{
			PostUpdate(*sub, flagged ? draw.position : parentPosition, flagged ? draw.rotation : parentRotation, subScale,
			           flagged ? &atom->savedDraw[1] : savedFrame);
		}
		// the creator's own step for the atom, once per effect step, last: after the atom's and its sub-collections'
		if (atom->creator != nullptr)
		{
			atom->creator->AfterAtomStep(*this, *atom);
		}
	}
}

void Effect::Process(float dt)
{
	if (std::exchange(_firstProcess, false))
	{
		static const bool trace = std::getenv("OPENBLACK_PSYS_TRACE") != nullptr;
		if (debug_env::TraceLogs(trace, "game"))
		{
			SPDLOG_LOGGER_INFO(spdlog::get("game"), "PSys trace: effect {} first process, two steps", _file->name);
		}
		Step(dt);
	}
	Step(dt);
}

void Effect::Step(float dt)
{
	// the step's random stream by the effect's net type, back to the "0" one at its end
	const game_random::particles::StepScope scope(_netType);
	_dt = dt;
	_floatValues.clear();
	for (const auto& object : _file->objects)
	{
		const auto& c = object.className;
		if (!c.ends_with("FloatProvider"))
		{
			continue;
		}
		float value = 1.0f;
		const float scaleBy = object.Float("ScaleBy", 1.0f);
		if (c == "ConstFloatProvider")
		{
			value = object.Float("ConstValue", 1.0f);
		}
		else if (c == "MagnitudeFloatProvider" || c == "MagnitudeTimesStrengthFloatProvider" || c == "StrengthFloatProvider")
		{
			// Strength = the process info's power (1 for an effect without a spell)
			float base = _magnitude;
			if (c == "StrengthFloatProvider")
			{
				base = _info.power;
			}
			else if (c == "MagnitudeTimesStrengthFloatProvider")
			{
				base = _magnitude * _info.power;
			}
			value = std::clamp(base * scaleBy, object.Float("Minimum", -1e6f), object.Float("Maximum", 1e6f));
		}
		else if (c == "RenderHandScaleFloatProvider")
		{
			value = _magnitude * scaleBy;
		}
		else if (c == "RenderHandScaleTimesStrengthFloatProvider")
		{
			// times the strength too, with no limits
			value = _magnitude * _info.power * scaleBy;
		}
		_floatValues.insert_or_assign(object.name, value);
	}
	for (auto& root : _roots)
	{
		UpdateCollection(*root);
	}
	_atomCount = 0;
	const std::function<void(const Collection&)> count = [&](const Collection& c) {
		_atomCount += c.atoms.size();
		for (const auto& atom : c.atoms)
		{
			for (const auto& sub : atom->subCollections)
			{
				count(*sub);
			}
		}
	};
	for (auto& root : _roots)
	{
		PostUpdate(*root, glm::vec3(0.0f), glm::mat3(1.0f), glm::vec3(1.0f), nullptr);
		count(*root);
	}
	_age += dt;
}

void Effect::CloseDown()
{
	if (!_closing)
	{
		_closing = true;
		_closeAge = _age;
	}
}

bool Effect::AnyCreatorLeft(const Collection& collection) const
{
	for (const auto& slot : collection.modifiers)
	{
		// a spell's effect with a class not ported yet lives until the spell closes it (inferred: that class may create
		// atoms, and ending the spell at once would cut its lifecycle short)
		// a flag 2 modifier keeps it too until it closes (KeepsAlive)
		const bool creates = slot.modifier->Creates() || (!_closing && slot.modifier->KeepsAlive()) ||
		                     (_sink != nullptr && !_closing && slot.modifier->Unported());
		if (slot.attached && creates && !(_closing && slot.modifier->removeOnCloseDown))
		{
			return true;
		}
	}
	for (const auto& atom : collection.atoms)
	{
		for (const auto& sub : atom->subCollections)
		{
			if (AnyCreatorLeft(*sub))
			{
				return true;
			}
		}
	}
	return false;
}

bool Effect::Finished() const
{
	if (_maxSpellAge > 0.0f && _age > _maxSpellAge)
	{
		return true;
	}
	if (_atomCount != 0)
	{
		return false;
	}
	return std::ranges::none_of(_roots, [this](const auto& root) { return AnyCreatorLeft(*root); });
}

void Effect::StepDecayingOffsets(uint32_t frameMs)
{
	// every decaying offset an atom of this effect has took one of its ids (NewDrawOffsetId: made, loaded, or shared
	// from a parent atom of the effect), so an effect that never gave one has none to step
	if (_drawOffsetIds == 0)
	{
#ifndef NDEBUG
		const auto none = [](const auto& self, const Collection& collection) -> bool {
			return std::ranges::all_of(collection.atoms, [&self](const auto& atom) {
				return !atom->decayingOffset.has_value() &&
				       std::ranges::all_of(atom->subCollections, [&self](const auto& sub) { return self(self, *sub); });
			});
		};
		assert(std::ranges::all_of(_roots, [&none](const auto& root) { return none(none, *root); }));
#endif
		return;
	}
	const auto step = [frameMs](const auto& self, Collection& collection) -> void {
		for (auto& atom : collection.atoms)
		{
			if (atom->decayingOffset.has_value())
			{
				atom->decayingOffset->Step(frameMs);
			}
			for (auto& sub : atom->subCollections)
			{
				self(self, *sub);
			}
		}
	};
	for (auto& root : _roots)
	{
		step(step, *root);
	}
}

size_t Effect::HandDrawnAtomCount() const
{
	const auto count = [](const auto& self, const Collection& collection) -> size_t {
		size_t total = 0;
		for (const auto& atom : collection.atoms)
		{
			if (atom->decayingOffset.has_value() && atom->decayingOffset->current != glm::vec3(0.0f))
			{
				++total;
			}
			for (const auto& sub : atom->subCollections)
			{
				total += self(self, *sub);
			}
		}
		return total;
	};
	size_t total = 0;
	for (const auto& root : _roots)
	{
		total += count(count, *root);
	}
	return total;
}

size_t Effect::CollectionCount() const
{
	const auto count = [](const auto& self, const Collection& collection) -> size_t {
		size_t total = 1;
		for (const auto& atom : collection.atoms)
		{
			for (const auto& sub : atom->subCollections)
			{
				total += self(self, *sub);
			}
		}
		return total;
	};
	size_t total = 0;
	for (const auto& root : _roots)
	{
		total += count(count, *root);
	}
	return total;
}

saved_draw::SavedDraw Effect::DrawnOf(const Atom& atom, const Collection& collection, float t)
{
	// the original's draw switch for the blend is always on: only the collection's flag 0x02 decides
	if ((collection.flags & 2) == 0)
	{
		return atom.savedDraw[1];
	}
	return saved_draw::Blend(atom.savedDraw[0], atom.savedDraw[1], saved_draw::BlendFraction(t));
}

float Effect::DrawnAlpha(const saved_draw::SavedDraw& drawn) const
{
	return DrawnAlpha(drawn.alpha);
}

float Effect::DrawnAlpha(uint8_t drawnAlpha) const
{
	return static_cast<float>(
	    saved_draw::WithEffectAlpha(drawnAlpha, static_cast<uint8_t>(std::clamp(_globalAlpha, 0.0f, 255.0f))));
}

uint8_t Effect::DrawnAlphaOf(const Atom& atom, const Collection& collection, float t)
{
	// DrawnOf's alpha, without blending the matrix
	if ((collection.flags & 2) == 0)
	{
		return atom.savedDraw[1].alpha;
	}
	return saved_draw::BlendAlpha(atom.savedDraw[0].alpha, atom.savedDraw[1].alpha, saved_draw::BlendFraction(t));
}

void Effect::LinkMoved(Collection& into, std::unique_ptr<Atom> atom)
{
	atom->linked = ++_links;
	into.relinked = true;
	into.atoms.insert(into.atoms.begin(), std::move(atom));
}

namespace
{
/// A collection's atoms in the order the draw walks them: the last linked first. That is the atoms from the back unless
/// one was moved in, which goes first, at the front, though it is the last linked
class DrawOrder
{
public:
	explicit DrawOrder(const Collection& collection)
	    : _atoms(collection.atoms)
	{
		if (collection.relinked)
		{
			_sorted.reserve(_atoms.size());
			for (const auto& atom : _atoms)
			{
				_sorted.push_back(&atom);
			}
			std::ranges::stable_sort(_sorted, [](const auto* a, const auto* b) { return (*a)->linked > (*b)->linked; });
		}
	}

	class Iterator
	{
	public:
		Iterator(const DrawOrder& order, size_t index)
		    : _order(&order)
		    , _index(index)
		{
		}
		const std::unique_ptr<Atom>& operator*() const { return _order->At(_index); }
		Iterator& operator++()
		{
			++_index;
			return *this;
		}
		bool operator!=(const Iterator& other) const { return _index != other._index; }

	private:
		const DrawOrder* _order;
		size_t _index;
	};

	[[nodiscard]] Iterator begin() const { return {*this, 0}; }
	[[nodiscard]] Iterator end() const { return {*this, _atoms.size()}; }

private:
	[[nodiscard]] const std::unique_ptr<Atom>& At(size_t index) const
	{
		return _sorted.empty() ? _atoms[_atoms.size() - 1 - index] : *_sorted[index];
	}

	const std::vector<std::unique_ptr<Atom>>& _atoms;
	std::vector<const std::unique_ptr<Atom>*> _sorted;
};
} // namespace

void Effect::CollectCollection(const Collection& collection, float t, std::vector<DrawAtom>& out, Creator::Kind kind,
                               const std::optional<glm::vec3>* hand, bool (*accepts)(const Creator*)) const
{
	// the draw walks a collection's atoms from the last linked one (DrawOrder), as it walks the effect's collections
	// and each atom's child collections from the newest one
	for (const auto& atom : DrawOrder(collection))
	{
		// an atom made a player's symbol is drawn as its sprites, whatever its creator
		if (atom->playerSymbol != nullptr)
		{
			if (kind == Creator::Kind::Sprite && atom->visible && atom->drawn && atom->Shown())
			{
				const auto& a = atom->previous;
				const auto& b = atom->current;
				const float k = (collection.flags & 2) != 0 ? std::clamp(t, 0.0f, 1.0f) : 1.0f;
				AppendPlayerSymbol(*atom, a.position + (b.position - a.position) * k + DrawOffsetOf(*atom, hand),
				                   a.scale + (b.scale - a.scale) * k,
				                   (a.alpha + (b.alpha - a.alpha) * k) * _globalAlpha / 255.0f, out);
			}
			continue;
		}
		if (atom->visible && atom->drawn && atom->Shown() && atom->creator != nullptr && atom->creator->kind == kind &&
		    !atom->objectGlow.has_value() && (accepts == nullptr || accepts(atom->creator)))
		{
			const auto& a = atom->previous;
			const auto& b = atom->current;
			// interpolated only when the collection's flag 0x02 is set, else the current state
			const float k = (collection.flags & 2) != 0 ? std::clamp(t, 0.0f, 1.0f) : 1.0f;
			const auto drawn = DrawnOf(*atom, collection, t);
			const float alpha = DrawnAlpha(drawn);
			if (alpha >= 1.0f)
			{
				// the drawn matrix and its scale blended from the atom's two kept matrices (DrawnOf); the animation
				// frame between the steps is its own lerp (frame_anim::ParticleFrameLerp, t' up to 5 when looped),
				// done whatever the interpolation flag
				out.push_back({atom->creator,
				               DrawnPlace(drawn) + DrawOffsetOf(*atom, hand),
				               DrawnRows(drawn),
				               drawn.scale,
				               a.stretch + (b.stretch - a.stretch) * k,
				               alpha,
				               graphics::frame_anim::ParticleFrameLerp(a.frame, b.frame, t, atom->creator->loopAnim),
				               {atom->colour[0], atom->colour[1], atom->colour[2]},
				               atom->specular,
				               atom.get()});
			}
		}
	}
	// every atom's child collections after all the collection's atoms, in the same order: the newest atom's and the
	// newest collection first
	for (const auto& atom : DrawOrder(collection))
	{
		for (auto sub = atom->subCollections.rbegin(); sub != atom->subCollections.rend(); ++sub)
		{
			CollectCollection(**sub, t, out, kind, hand, accepts);
		}
	}
}

bool Effect::AnyCollectedOf(const Collection& collection, float t, Creator::Kind kind, bool (*accepts)(const Creator*)) const
{
	// CollectCollection's tests for an atom it adds (a player's symbol is never taken here)
	for (const auto& atom : collection.atoms)
	{
		if (atom->playerSymbol == nullptr && atom->visible && atom->drawn && atom->Shown() && atom->creator != nullptr &&
		    atom->creator->kind == kind && !atom->objectGlow.has_value() &&
		    DrawnAlpha(DrawnAlphaOf(*atom, collection, t)) >= 1.0f && accepts(atom->creator))
		{
			return true;
		}
	}
	for (const auto& atom : collection.atoms)
	{
		for (const auto& sub : atom->subCollections)
		{
			if (AnyCollectedOf(*sub, t, kind, accepts))
			{
				return true;
			}
		}
	}
	return false;
}

bool Effect::AnyCollected(float t, Creator::Kind kind, bool (*accepts)(const Creator*)) const
{
	return std::ranges::any_of(_roots, [&](const auto& root) { return AnyCollectedOf(*root, t, kind, accepts); });
}

void Effect::Collect(float t, std::vector<DrawAtom>& out, Creator::Kind kind, const std::optional<glm::vec3>* hand,
                     bool (*accepts)(const Creator*)) const
{
	assert(accepts == nullptr || kind != Creator::Kind::Sprite);
	for (auto root = _roots.rbegin(); root != _roots.rend(); ++root)
	{
		CollectCollection(**root, t, out, kind, hand, accepts);
	}
}

void Effect::CollectChainsOf(const Collection& collection, float t, std::vector<DrawChain>& out,
                             const std::optional<glm::vec3>* hand) const
{
	// one ribbon per collection: its joints in list order, the same interpolation as CollectCollection but with no
	// alpha cut-off (a dark joint is still part of the strip)
	DrawChain chain {nullptr, {}, &collection, _origin};
	for (const auto& atom : collection.atoms)
	{
		if (atom->visible && atom->drawn && atom->Shown() && atom->creator != nullptr &&
		    atom->creator->kind == Creator::Kind::Chain && !atom->objectGlow.has_value())
		{
			const auto& a = atom->previous;
			const auto& b = atom->current;
			// the joints are drawn the same way: no interpolation without the collection's flag 0x02
			const float k = (collection.flags & 2) != 0 ? std::clamp(t, 0.0f, 1.0f) : 1.0f;
			const auto drawn = DrawnOf(*atom, collection, t);
			chain.creator = atom->creator;
			chain.joints.push_back({atom->creator,
			                        DrawnPlace(drawn) + DrawOffsetOf(*atom, hand),
			                        DrawnRows(drawn),
			                        drawn.scale,
			                        a.stretch + (b.stretch - a.stretch) * k,
			                        static_cast<float>(drawn.alpha),
			                        graphics::frame_anim::ParticleFrameLerp(a.frame, b.frame, t, atom->creator->loopAnim),
			                        {atom->colour[0], atom->colour[1], atom->colour[2]},
			                        atom->specular,
			                        atom.get()});
		}
		for (const auto& sub : atom->subCollections)
		{
			CollectChainsOf(*sub, t, out, hand);
		}
	}
	if (chain.joints.size() > 1)
	{
		out.push_back(std::move(chain));
	}
}

void Effect::CollectChains(float t, std::vector<DrawChain>& out, const std::optional<glm::vec3>* hand) const
{
	for (const auto& root : _roots)
	{
		CollectChainsOf(*root, t, out, hand);
	}
}

void Effect::CollectOrderedOf(const Collection& collection, float t, std::vector<OrderedItem>& items,
                              std::vector<DrawChain>& chains, const std::optional<glm::vec3>* hand) const
{
	// the collection's atoms (the newest first, as CollectCollection), then its chain (sorted or drawn now, by the draw
	// path), then every atom's child collections. The atoms are interpolated as CollectCollection does (its alpha
	// cut-off) and the joints as CollectChainsOf does (none)
	// interpolated only when the collection's flag 0x02 is set, else the current state
	const float k = (collection.flags & 2) != 0 ? std::clamp(t, 0.0f, 1.0f) : 1.0f;
	DrawChain chain {nullptr, {}, &collection, _origin};
	for (const auto& atom : DrawOrder(collection))
	{
		if (atom->playerSymbol != nullptr && atom->visible && atom->drawn && atom->Shown())
		{
			// a player's symbol: its sprites, drawn where it is in the order
			const auto& a = atom->previous;
			const auto& b = atom->current;
			std::vector<DrawAtom> sprites;
			AppendPlayerSymbol(*atom, a.position + (b.position - a.position) * k + DrawOffsetOf(*atom, hand),
			                   a.scale + (b.scale - a.scale) * k, (a.alpha + (b.alpha - a.alpha) * k) * _globalAlpha / 255.0f,
			                   sprites);
			for (auto& sprite : sprites)
			{
				items.push_back({std::move(sprite), -1});
			}
			continue;
		}
		if (!atom->visible || !atom->drawn || !atom->Shown() || atom->creator == nullptr || atom->playerSymbol != nullptr)
		{
			continue;
		}
		const auto& a = atom->previous;
		const auto& b = atom->current;
		// an atom laying a shell over an object's model is drawn as that shell, whatever its creator and its alpha (the
		// shell's colour carries its collection's fade)
		const bool glow = atom->objectGlow.has_value();
		const bool joint = !glow && atom->creator->kind == Creator::Kind::Chain;
		const auto kept = DrawnOf(*atom, collection, t);
		const float alpha = joint ? static_cast<float>(kept.alpha) : DrawnAlpha(kept);
		if (!joint && !glow && alpha < 1.0f)
		{
			continue;
		}
		DrawAtom drawn {atom->creator,
		                DrawnPlace(kept) + DrawOffsetOf(*atom, hand),
		                DrawnRows(kept),
		                kept.scale,
		                a.stretch + (b.stretch - a.stretch) * k,
		                alpha,
		                graphics::frame_anim::ParticleFrameLerp(a.frame, b.frame, t, atom->creator->loopAnim),
		                {atom->colour[0], atom->colour[1], atom->colour[2]},
		                atom->specular,
		                atom.get()};
		drawn.objectGlow = atom->objectGlow;
		if (joint)
		{
			chain.creator = atom->creator;
			chain.joints.push_back(drawn);
		}
		else
		{
			items.push_back({drawn, -1});
		}
	}
	// the walk went newest first; the ribbon keeps its joints in their own order
	std::ranges::reverse(chain.joints);
	if (chain.joints.size() > 1)
	{
		items.push_back({chain.joints[chain.joints.size() / 2], static_cast<int>(chains.size())});
		chains.push_back(std::move(chain));
	}
	for (const auto& atom : DrawOrder(collection))
	{
		for (auto sub = atom->subCollections.rbegin(); sub != atom->subCollections.rend(); ++sub)
		{
			CollectOrderedOf(**sub, t, items, chains, hand);
		}
	}
}

void Effect::CollectOrdered(float t, std::vector<OrderedItem>& items, std::vector<DrawChain>& chains,
                            const std::optional<glm::vec3>* hand) const
{
	for (auto root = _roots.rbegin(); root != _roots.rend(); ++root)
	{
		CollectOrderedOf(**root, t, items, chains, hand);
	}
}

void Effect::CollectShowersOf(const Collection& collection, float t, std::vector<DrawShower>& out) const
{
	const float k = (collection.flags & 2) != 0 ? std::clamp(t, 0.0f, 1.0f) : 1.0f;
	for (const auto& atom : DrawOrder(collection))
	{
		if (!atom->visible || !atom->drawn || !atom->Shown() || atom->shower == nullptr)
		{
			continue;
		}
		const float lerped = atom->previous.alpha + (atom->current.alpha - atom->previous.alpha) * k;
		auto alpha = static_cast<uint32_t>(std::clamp(lerped, 0.0f, 255.0f));
		const auto global = static_cast<uint32_t>(std::clamp(_globalAlpha, 0.0f, 255.0f));
		if (global != 0xFF)
		{
			alpha = (global * alpha) >> 8;
		}
		out.push_back({atom->shower, static_cast<uint8_t>(alpha)});
	}
	for (const auto& atom : DrawOrder(collection))
	{
		for (auto sub = atom->subCollections.rbegin(); sub != atom->subCollections.rend(); ++sub)
		{
			CollectShowersOf(**sub, t, out);
		}
	}
}

void Effect::CollectShowers(float t, std::vector<DrawShower>& out) const
{
	for (auto root = _roots.rbegin(); root != _roots.rend(); ++root)
	{
		CollectShowersOf(**root, t, out);
	}
}

void Effect::KeepDrawnJointsOf(const Collection& collection, float t, const std::optional<glm::vec3>* hand) const
{
	// the joints CollectChainsOf draws, as it draws them; the colour's alpha is the drawn one through the effect's
	const auto effectAlpha = static_cast<uint8_t>(std::clamp(_globalAlpha, 0.0f, 255.0f));
	for (const auto& atom : collection.atoms)
	{
		const auto joint = static_cast<size_t>(atom->chainJoint);
		if (atom->visible && atom->drawn && atom->Shown() && atom->creator != nullptr &&
		    atom->creator->kind == Creator::Kind::Chain && !atom->objectGlow.has_value() && atom->chainJoint >= 0 &&
		    joint < collection.chainJoints.size())
		{
			const auto drawn = DrawnOf(*atom, collection, t);
			auto& kept = collection.chainJoints[joint];
			kept.position = DrawnPlace(drawn) + DrawOffsetOf(*atom, hand);
			kept.scale = drawn.scale;
			kept.colour = openblack::argb_colour::Argb(atom->colour[0], atom->colour[1], atom->colour[2],
			                                           saved_draw::WithEffectAlpha(drawn.alpha, effectAlpha));
			kept.specular = atom->specular;
			kept.drawn = true;
			collection.chainDrawn = true;
		}
		for (const auto& sub : atom->subCollections)
		{
			KeepDrawnJointsOf(*sub, t, hand);
		}
	}
}

void Effect::KeepDrawnJoints(float t, const std::optional<glm::vec3>* hand) const
{
	for (const auto& root : _roots)
	{
		KeepDrawnJointsOf(*root, t, hand);
	}
}
