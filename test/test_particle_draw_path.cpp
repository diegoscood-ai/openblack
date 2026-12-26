/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// The three draw paths of a PSys effect (particles::DrawPath, Particles/ParticleManager.h): the sorted draw = Sorted, the added
// drawing (one Z object) = Queued, the immediate draw = Immediate (the hand); and the order the queued draw walks an
// effect's atoms in: the collection's atoms, its chain, then each atom's child collections.

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "Particles/ParticleEffect.h"
#include "Particles/ParticleManager.h"
#include "Particles/ParticleSpellFile.h"

using namespace openblack;
using namespace openblack::particles;

namespace
{
std::string Zeros(int from)
{
	std::string zeros;
	for (int i = from; i < 25; ++i)
	{
		zeros += " 0";
	}
	return zeros;
}

std::string CreateRule(const char* name, int group, const char* creator, const char* nextGroups)
{
	return std::string("BEGINCLASS CreateRuleAnAtom ") + name + "\nBEGINPROPERTIES\n" + "PROPERTY Group INTEGER " +
	       std::to_string(group) + "\n" + "PROPERTY NextGroups ARRAY " + nextGroups + "\n" + "PROPERTY PCreator PERSIS_PNTR " +
	       creator + "\n" + "ENDPROPERTIES\nENDCLASS\n";
}

/// Group 0 (initially created): a sprite A whose atom opens group 1, two chain joints B and C, a point D; group 1: a
/// sprite E. Each create rule makes one atom at its first step, in file order.
std::shared_ptr<const File> OrderFile()
{
	std::string text = "BEGINPROPERTIES\n"
	                   "PROPERTY DeleteOnCloseDown BOOL 1\n"
	                   "PROPERTY Hierarchies ARRAY SIZE 25 0" +
	                   Zeros(1) +
	                   "\n"
	                   "PROPERTY InitiallyCreated ARRAY SIZE 25 1" +
	                   Zeros(1) +
	                   "\n"
	                   "PROPERTY MaxSpellAge FLOAT 100\n"
	                   "ENDPROPERTIES\n"
	                   "BEGINCLASS ParticleSpriteCreator SpriteA\nBEGINPROPERTIES\nPROPERTY InitialScale FLOAT 1\n"
	                   "ENDPROPERTIES\nENDCLASS\n"
	                   "BEGINCLASS ParticleSpriteCreator SpriteE\nBEGINPROPERTIES\nPROPERTY InitialScale FLOAT 2\n"
	                   "ENDPROPERTIES\nENDCLASS\n"
	                   "BEGINCLASS ParticleChainCreator Joint\nBEGINPROPERTIES\nPROPERTY InitialScale FLOAT 1\n"
	                   "ENDPROPERTIES\nENDCLASS\n"
	                   "BEGINCLASS ParticlePointCreator Point\nBEGINPROPERTIES\nPROPERTY InitialScale FLOAT 1\n"
	                   "ENDPROPERTIES\nENDCLASS\n";
	text += CreateRule("A", 0, "SpriteA", "SIZE 1 1");
	text += CreateRule("B", 0, "Joint", "SIZE 0");
	text += CreateRule("C", 0, "Joint", "SIZE 0");
	text += CreateRule("D", 0, "Point", "SIZE 0");
	text += CreateRule("E", 1, "SpriteE", "SIZE 0");
	auto file = File::Parse(text, "test_draw_path");
	EXPECT_TRUE(file.has_value());
	return file.has_value() ? std::make_shared<const File>(std::move(*file)) : nullptr;
}

/// An effect of the manager stepped twice (the child collection is made by A's first step, its atom by the next)
uint32_t StartStepped(glm::vec3 origin)
{
	const auto id = manager::Start(OrderFile(), origin, 1.0f);
	EXPECT_NE(id, 0u);
	auto* effect = manager::Find(id);
	if (effect != nullptr)
	{
		effect->Step(0.1f);
		effect->Step(0.1f);
	}
	return id;
}

bool InSorted(const manager::SortedFrame& frame, uint32_t id)
{
	for (const auto& atom : frame.sprites)
	{
		if (atom.effect == id)
		{
			return true;
		}
	}
	return false;
}

bool InList(const std::vector<manager::OrderedEffect>& effects, uint32_t id)
{
	for (const auto& effect : effects)
	{
		if (effect.effect == id)
		{
			return true;
		}
	}
	return false;
}

bool InDrawables(const std::vector<manager::Drawable>& drawables, uint32_t id)
{
	return std::ranges::any_of(drawables, [id](const auto& drawable) { return drawable.effect == id; });
}

bool InChains(const std::vector<Effect::DrawChain>& chains, uint32_t id)
{
	return std::ranges::any_of(chains, [id](const auto& chain) { return chain.effect == id; });
}

/// Whether any of the five draw lists has the effect
bool InAnyList(uint32_t id)
{
	return InSorted(manager::CollectSorted(), id) || InList(manager::CollectQueued(), id) ||
	       InList(manager::HandEffects(), id) || InDrawables(manager::Collect(), id) || InChains(manager::CollectChains(), id);
}

/// The effects a test starts (with their draw paths) go after it, also when an ASSERT stops it before its Delete
class ParticleDrawPath: public ::testing::Test
{
protected:
	void TearDown() override { manager::Clear(); }
};
} // namespace

TEST_F(ParticleDrawPath, DefaultIsSorted)
{
	// a spell draws its effect sorted, as every other sorted site: Start and StartForSpell
	const auto id = manager::Start(OrderFile(), glm::vec3(0.0f), 1.0f);
	ASSERT_NE(id, 0u);
	EXPECT_EQ(manager::GetDrawPath(id), DrawPath::Sorted);
	manager::Delete(id);
	EXPECT_EQ(manager::GetDrawPath(id), DrawPath::Sorted); // a missing id
}

// An effect the turn steps, such as a creature's gesture chain, keeps the process info its owner last gave it: where
// the hand it follows is and whether it still makes anything; a missing id is left alone
TEST_F(ParticleDrawPath, AnEffectTheTurnStepsKeepsTheProcessInfoItWasGiven)
{
	const auto id = manager::Start(OrderFile(), glm::vec3(0.0f), 1.0f);
	ASSERT_NE(id, 0u);
	manager::SetProcessInfo(id, {.handPos = glm::vec3(1.0f, 2.0f, 3.0f), .enabled = false});
	const auto* effect = manager::Find(id);
	ASSERT_NE(effect, nullptr);
	EXPECT_EQ(effect->GetProcessInfo().handPos, glm::vec3(1.0f, 2.0f, 3.0f));
	EXPECT_FALSE(effect->GetProcessInfo().enabled);
	manager::SetProcessInfo(id, {.handPos = glm::vec3(4.0f, 5.0f, 6.0f), .enabled = true});
	EXPECT_EQ(manager::Find(id)->GetProcessInfo().handPos, glm::vec3(4.0f, 5.0f, 6.0f));
	EXPECT_TRUE(manager::Find(id)->GetProcessInfo().enabled);
	manager::Delete(id);
	manager::SetProcessInfo(id, {.enabled = true});
	EXPECT_EQ(manager::Find(id), nullptr);
}

TEST_F(ParticleDrawPath, SpotVisualContainers)
{
	// a spot visual's container is queued when its GSpotVisualInfo's SingleZSort is 1, else sorted
	EXPECT_EQ(manager::SpotVisualDrawPath(1), DrawPath::Queued);
	EXPECT_EQ(manager::SpotVisualDrawPath(0), DrawPath::Sorted);
	EXPECT_EQ(manager::SpotVisualDrawPath(2), DrawPath::Sorted);
}

TEST_F(ParticleDrawPath, EachPathInItsOwnList)
{
	const auto sorted = StartStepped(glm::vec3(1.0f, 0.0f, 0.0f));
	const auto queued = StartStepped(glm::vec3(2.0f, 0.0f, 0.0f));
	const auto hand = StartStepped(glm::vec3(3.0f, 0.0f, 0.0f));
	// the seed graphic on a ball / an icon and the hand's effect
	manager::SetDrawPath(queued, DrawPath::Queued);
	manager::SetDrawPath(hand, DrawPath::Immediate);
	EXPECT_EQ(manager::GetDrawPath(queued), DrawPath::Queued);
	EXPECT_EQ(manager::GetDrawPath(hand), DrawPath::Immediate);

	const auto frame = manager::CollectSorted();
	EXPECT_TRUE(InSorted(frame, sorted));
	EXPECT_FALSE(InSorted(frame, queued));
	EXPECT_FALSE(InSorted(frame, hand));
	const auto queuedList = manager::CollectQueued();
	EXPECT_FALSE(InList(queuedList, sorted));
	EXPECT_TRUE(InList(queuedList, queued));
	EXPECT_FALSE(InList(queuedList, hand));
	const auto handList = manager::HandEffects();
	EXPECT_FALSE(InList(handList, sorted));
	EXPECT_FALSE(InList(handList, queued));
	EXPECT_TRUE(InList(handList, hand));
	for (const auto& effect : queuedList)
	{
		if (effect.effect == queued)
		{
			// the single Z object's point: the effect's origin
			EXPECT_FLOAT_EQ(effect.origin.x, 2.0f);
			EXPECT_EQ(effect.path, DrawPath::Queued);
		}
	}

	// the old entry point still gives every effect, now with its path and id
	int seen = 0;
	for (const auto& drawable : manager::Collect())
	{
		if (drawable.effect == sorted || drawable.effect == queued || drawable.effect == hand)
		{
			++seen;
			EXPECT_EQ(drawable.path, manager::GetDrawPath(drawable.effect));
		}
	}
	EXPECT_EQ(seen, 3);

	// a Sorted effect's sprites: one entry each, at the sprite's own point, and its
	// chain at the joint n / 2
	int sprites = 0;
	for (const auto& atom : frame.sprites)
	{
		if (atom.effect == sorted)
		{
			++sprites;
			EXPECT_EQ(atom.key, atom.atom.position);
		}
	}
	EXPECT_EQ(sprites, 2);
	int chains = 0;
	for (const auto& chain : frame.chains)
	{
		if (chain.effect == sorted)
		{
			++chains;
			ASSERT_EQ(chain.chain.joints.size(), 2u);
			EXPECT_EQ(chain.key, chain.chain.joints[1].position);
			EXPECT_EQ(chain.chain.path, DrawPath::Sorted);
		}
	}
	EXPECT_EQ(chains, 1);

	manager::Delete(sorted);
	manager::Delete(queued);
	manager::Delete(hand);
}

TEST_F(ParticleDrawPath, QueuedEffectsOrder)
{
	const auto id = StartStepped(glm::vec3(0.0f));
	manager::SetDrawPath(id, DrawPath::Queued);
	const auto list = manager::CollectQueued();
	const manager::OrderedEffect* effect = nullptr;
	for (const auto& e : list)
	{
		if (e.effect == id)
		{
			effect = &e;
		}
	}
	ASSERT_NE(effect, nullptr);
	// the root collection's atoms, the newest first, D then A (the joints B, C are not drawn on their own), then its
	// chain, then A's child collection with E
	ASSERT_EQ(effect->items.size(), 4u);
	EXPECT_EQ(effect->items[0].chain, -1);
	EXPECT_EQ(effect->items[0].atom.creator->kind, Creator::Kind::Point); // D
	EXPECT_EQ(effect->items[1].chain, -1);
	EXPECT_EQ(effect->items[1].atom.creator->kind, Creator::Kind::Sprite);
	EXPECT_FLOAT_EQ(effect->items[1].atom.creator->initialScale, 1.0f);   // A
	EXPECT_EQ(effect->items[2].chain, 0);                                 // B-C
	ASSERT_EQ(effect->chains.size(), 1u);
	EXPECT_EQ(effect->chains[0].joints.size(), 2u);
	EXPECT_EQ(effect->chains[0].effect, id);
	EXPECT_EQ(effect->items[3].atom.creator->kind, Creator::Kind::Sprite);
	EXPECT_FLOAT_EQ(effect->items[3].atom.creator->initialScale, 2.0f); // E
	manager::Delete(id);
}

TEST_F(ParticleDrawPath, DrawnByDefault)
{
	// every effect is drawn until its owner says otherwise: each path's list and the old entry points have it
	const auto sorted = StartStepped(glm::vec3(1.0f, 0.0f, 0.0f));
	const auto queued = StartStepped(glm::vec3(2.0f, 0.0f, 0.0f));
	const auto hand = StartStepped(glm::vec3(3.0f, 0.0f, 0.0f));
	manager::SetDrawPath(queued, DrawPath::Queued);
	manager::SetDrawPath(hand, DrawPath::Immediate);
	EXPECT_TRUE(InSorted(manager::CollectSorted(), sorted));
	EXPECT_TRUE(InList(manager::CollectQueued(), queued));
	EXPECT_TRUE(InList(manager::HandEffects(), hand));
	for (const auto id : {sorted, queued, hand})
	{
		EXPECT_TRUE(InDrawables(manager::Collect(), id));
		EXPECT_TRUE(InChains(manager::CollectChains(), id));
	}
}

TEST_F(ParticleDrawPath, NotDrawnIsInNoList)
{
	// an effect its owner does not draw is in none of the draw lists, whatever its path; the others stay
	const auto sorted = StartStepped(glm::vec3(1.0f, 0.0f, 0.0f));
	const auto queued = StartStepped(glm::vec3(2.0f, 0.0f, 0.0f));
	const auto hand = StartStepped(glm::vec3(3.0f, 0.0f, 0.0f));
	const auto other = StartStepped(glm::vec3(4.0f, 0.0f, 0.0f));
	manager::SetDrawPath(queued, DrawPath::Queued);
	manager::SetDrawPath(hand, DrawPath::Immediate);
	for (const auto id : {sorted, queued, hand})
	{
		manager::SetDrawn(id, false);
	}
	for (const auto id : {sorted, queued, hand})
	{
		EXPECT_FALSE(InAnyList(id));
		// it is still running
		EXPECT_NE(manager::Find(id), nullptr);
	}
	EXPECT_TRUE(InSorted(manager::CollectSorted(), other));
	EXPECT_TRUE(InDrawables(manager::Collect(), other));
	EXPECT_TRUE(InChains(manager::CollectChains(), other));
}

TEST_F(ParticleDrawPath, DrawnAgain)
{
	// the flag stays until changed: drawn again, the effect is back in its lists
	const auto id = StartStepped(glm::vec3(0.0f));
	manager::SetDrawn(id, false);
	EXPECT_FALSE(InAnyList(id));
	// a second frame's lists: still left out
	EXPECT_FALSE(InAnyList(id));
	manager::SetDrawn(id, true);
	EXPECT_TRUE(InSorted(manager::CollectSorted(), id));
	EXPECT_TRUE(InDrawables(manager::Collect(), id));
	EXPECT_TRUE(InChains(manager::CollectChains(), id));
}

TEST_F(ParticleDrawPath, NotDrawnMissingId)
{
	// a missing id is ignored, and no effect is made for it
	manager::SetDrawn(12345u, false);
	EXPECT_EQ(manager::Find(12345u), nullptr);
	const auto id = StartStepped(glm::vec3(0.0f));
	EXPECT_TRUE(InSorted(manager::CollectSorted(), id));
}

// an effect's owner sets its magnitude each frame (the gesture chain follows the size its creature has grown to); an
// id no effect has is left alone
TEST_F(ParticleDrawPath, TheOwnerSetsAnEffectsMagnitude)
{
	const auto id = manager::Start(OrderFile(), glm::vec3(0.0f), 1.0f);
	ASSERT_NE(id, 0u);
	manager::SetMagnitude(id, 2.5f);
	ASSERT_NE(manager::Find(id), nullptr);
	EXPECT_EQ(manager::Find(id)->GetMagnitude(), 2.5f);
	manager::SetMagnitude(12345u, 4.0f);
	EXPECT_EQ(manager::Find(12345u), nullptr);
}

TEST(ParticleSortedList, AMeshPieceIsOnlyDrawnAtOnceWithNoListOfItsOwn)
{
	using particles::Creator;
	EXPECT_EQ(manager::SortedListOf(Creator::Kind::MeshPiece, false, ""), manager::SortedList::AtOnceOnly);
	EXPECT_TRUE(manager::DrawnAtOnce(Creator::Kind::MeshPiece, ""));
	// a SurfRevol surface is drawn at once too, and keeps its list for its vertices
	EXPECT_EQ(manager::SortedListOf(Creator::Kind::Other, false, "ZR_SurfRevol"), manager::SortedList::Surfaces);
	EXPECT_TRUE(manager::DrawnAtOnce(Creator::Kind::Other, "ZR_SurfRevol"));
	// the others keep their lists and their Z objects
	EXPECT_EQ(manager::SortedListOf(Creator::Kind::Sprite, false, ""), manager::SortedList::Sprites);
	EXPECT_EQ(manager::SortedListOf(Creator::Kind::Mesh, false, ""), manager::SortedList::Meshes);
	EXPECT_EQ(manager::SortedListOf(Creator::Kind::Other, true, ""), manager::SortedList::Mists);
	EXPECT_EQ(manager::SortedListOf(Creator::Kind::Point, false, ""), manager::SortedList::Others);
	EXPECT_FALSE(manager::DrawnAtOnce(Creator::Kind::Sprite, ""));
}
