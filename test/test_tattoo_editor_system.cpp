/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#define LOCATOR_IMPLEMENTATIONS

#include <array>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <entt/entity/entity.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <gtest/gtest.h>

#include "Creature/CreatureRig.h"
#include "ECS/Systems/Implementations/TattooEditorSystem.h"

using namespace openblack;
using namespace openblack::ecs::systems;
using creature_tattoo::Slot;
using creature_tattoo::Slots;
using creature_tattoo_editor::SiteOnScreen;

namespace
{
constexpr auto k_Creature = static_cast<entt::entity>(7);
/// The body the Players page's editor shows
constexpr auto k_Shown = static_cast<entt::entity>(8);
constexpr glm::u8vec3 k_Green {0, 200, 0};

/// The skins the editor writes to, a creature's slots at a time
class FakeSkin final: public TattooEditorSystem::Skin
{
public:
	explicit FakeSkin(std::map<entt::entity, Slots>& skins, std::vector<creature_face::Face>& faces, std::string& masks,
	                  int& repaints)
	    : _skins(skins)
	    , _faces(faces)
	    , _masks(masks)
	    , _repaints(repaints)
	{
	}
	[[nodiscard]] std::optional<Slots> Read(entt::entity creature) const override
	{
		const auto found = _skins.find(creature);
		return found != _skins.end() ? std::optional(found->second) : std::nullopt;
	}
	void Write(entt::entity creature, size_t slot, const Slot& tattoo) override { _skins.at(creature).at(slot) = tattoo; }
	void CopyPullsFace(creature_face::Face face) override { _faces.push_back(face); }
	/// 'P' for tattoos put on as a drag's end puts them, 'R' for the masks made again from the block the creature has
	void PutOn(entt::entity creature, const Slots& slots) override
	{
		_skins.at(creature) = slots;
		_masks.push_back('P');
	}
	void RemakeMasks(entt::entity /*creature*/) override { _masks.push_back('R'); }
	void DestroyShown(entt::entity shown) override { _skins.erase(shown); }
	void Repaint() override { ++_repaints; }

private:
	std::map<entt::entity, Slots>& _skins;
	std::vector<creature_face::Face>& _faces;
	std::string& _masks;
	int& _repaints;
};

struct Fixture
{
	std::map<entt::entity, Slots> skins {{k_Creature, Slots {}}};
	std::vector<creature_face::Face> faces;
	std::string masks;
	int repaints {0};
	TattooEditorSystem editor {std::make_unique<FakeSkin>(skins, faces, masks, repaints)};
	/// One place, at the middle of the screen, facing the camera
	std::array<SiteOnScreen, 1> sites {SiteOnScreen {.site = 4, .screen = {400, 300}, .facingCamera = 1.0f}};

	void OverThePlace() { editor.Hover(sites, {400, 300}); }
	void AwayFromIt() { editor.Hover(sites, {0, 0}); }
};
} // namespace

TEST(TattooEditorSystem, OpensOnACreatureWithItsTattoosAndView)
{
	Fixture f;
	f.skins.at(k_Creature).at(2) = {.design = 3, .site = 1, .colour = k_Green};
	const creature_tattoo_editor::Orbit view {.eye = {1.0f, 2.0f, 3.0f}, .focus = {0.0f, 1.0f, 0.0f}};
	f.editor.Open(k_Creature, view);
	EXPECT_TRUE(f.editor.IsOpen());
	EXPECT_EQ(f.editor.GetCreature(), k_Creature);
	EXPECT_EQ(f.editor.GetSession().slots, f.skins.at(k_Creature));
	EXPECT_EQ(f.editor.GetView().eye, view.eye);
}

TEST(TattooEditorSystem, ASymbolDroppedOverAPlaceGoesIntoTheSkin)
{
	Fixture f;
	f.editor.Open(k_Creature, {});
	f.AwayFromIt();
	EXPECT_FALSE(f.editor.Drop(9, k_Green));
	EXPECT_TRUE(f.skins.at(k_Creature).at(0).Empty());
	f.OverThePlace();
	EXPECT_EQ(f.editor.GetHoveredSite(), 4);
	EXPECT_TRUE(f.editor.Drop(9, k_Green));
	EXPECT_EQ(f.skins.at(k_Creature).at(0), (Slot {.design = 9, .site = 4, .colour = k_Green}));
}

TEST(TattooEditorSystem, LiftingTakesTheTattooOffTheSkin)
{
	Fixture f;
	f.editor.Open(k_Creature, {});
	f.OverThePlace();
	ASSERT_TRUE(f.editor.Drop(9, k_Green));
	const auto lifted = f.editor.Lift();
	ASSERT_TRUE(lifted.has_value());
	EXPECT_EQ(lifted->design, 9);
	EXPECT_EQ(lifted->colour, k_Green);
	EXPECT_TRUE(f.skins.at(k_Creature).at(0).Empty());
	f.AwayFromIt();
	EXPECT_FALSE(f.editor.Lift().has_value());
}

TEST(TattooEditorSystem, TheShownCopySmilesAtATattooPutOnAndLooksSadAtOneLiftedOff)
{
	Fixture f;
	f.editor.Open(k_Creature, {});
	// dropped over no place: no tattoo, no face
	f.AwayFromIt();
	EXPECT_FALSE(f.editor.Drop(9, k_Green));
	EXPECT_TRUE(f.faces.empty());
	// pressed away from every place: no face
	EXPECT_FALSE(f.editor.Lift().has_value());
	EXPECT_TRUE(f.faces.empty());
	f.OverThePlace();
	ASSERT_TRUE(f.editor.Drop(9, k_Green));
	ASSERT_TRUE(f.editor.Lift().has_value());
	// nothing left there to lift: the press still looks sad, and still writes the tattoos
	f.skins.at(k_Creature).at(0) = {};
	EXPECT_FALSE(f.editor.Lift().has_value());
	EXPECT_EQ(f.skins.at(k_Creature).at(0), (Slot {.design = 9, .site = creature_tattoo::k_NoSite, .colour = k_Green}));
	EXPECT_TRUE(f.editor.GetSession().changed);
	EXPECT_EQ(f.faces, (std::vector {creature_face::Face::Smile, creature_face::Face::Sad, creature_face::Face::Sad}));
	EXPECT_EQ(TattooEditorSystem::k_TattooFaceMs, 1800.0f);
}

TEST(TattooEditorSystem, CancelPutsBackTheTattoosItOpenedWith)
{
	Fixture f;
	f.skins.at(k_Creature).at(5) = {.design = 1, .site = 0, .colour = k_Green};
	const auto before = f.skins.at(k_Creature);
	f.editor.Open(k_Creature, {});
	f.OverThePlace();
	ASSERT_TRUE(f.editor.Drop(9, k_Green));
	ASSERT_NE(f.skins.at(k_Creature), before);
	f.editor.Cancel();
	EXPECT_EQ(f.skins.at(k_Creature), before);
	EXPECT_FALSE(f.editor.IsOpen());
}

TEST(TattooEditorSystem, TheMasksAreMadeAgainAsItOpensAtEachPressAndAtEachDragsEndButNotAtCancel)
{
	Fixture f;
	f.editor.Open(k_Creature, {});
	EXPECT_EQ(f.masks, "R");
	// a drag's end over no place still puts the tattoos on
	f.AwayFromIt();
	EXPECT_FALSE(f.editor.Drop(9, k_Green));
	EXPECT_EQ(f.masks, "RP");
	f.OverThePlace();
	ASSERT_TRUE(f.editor.Drop(9, k_Green));
	ASSERT_TRUE(f.editor.Lift().has_value());
	EXPECT_EQ(f.masks, "RPPR");
	f.editor.Cancel();
	EXPECT_EQ(f.masks, "RPPR");
}

TEST(TattooEditorSystem, OkKeepsTheTattoosAndClosesOrWarnsFirst)
{
	Fixture f;
	f.editor.Open(k_Creature, {});
	f.OverThePlace();
	ASSERT_TRUE(f.editor.Drop(9, k_Green));
	EXPECT_EQ(f.editor.Ok(true), creature_tattoo_editor::Accept::Warn);
	EXPECT_TRUE(f.editor.IsOpen());
	f.editor.Answered();
	EXPECT_EQ(f.editor.Ok(true), creature_tattoo_editor::Accept::Close);
	EXPECT_FALSE(f.editor.IsOpen());
	EXPECT_EQ(f.skins.at(k_Creature).at(0).design, 9);
}

TEST(TattooEditorSystem, TheViewTurnsOnlyWhileOpen)
{
	Fixture f;
	const creature_tattoo_editor::Orbit view {.eye = {10.0f, 5.0f, 0.0f}, .focus = {0.0f, 0.0f, 0.0f}};
	f.editor.Open(k_Creature, view);
	f.editor.Steer({100, 100}, {0, 100}, 16.0f);
	f.editor.Update(16.0f);
	EXPECT_NE(f.editor.GetView().eye, view.eye);
	f.editor.Close();
	const auto stopped = f.editor.GetView().eye;
	f.editor.Update(16.0f);
	EXPECT_EQ(f.editor.GetView().eye, stopped);
}

TEST(TattooEditorSystem, ACreatureGoneTakesNoTattoos)
{
	// A land change takes the creature away while the editor is open on it: Cancel then writes nothing, to it or to
	// whatever is given its id next
	Fixture f;
	f.editor.Open(k_Creature, {});
	f.OverThePlace();
	ASSERT_TRUE(f.editor.Drop(9, k_Green));
	f.skins.erase(k_Creature);
	EXPECT_NO_THROW(f.editor.Cancel());
	EXPECT_FALSE(f.editor.IsOpen());
	EXPECT_TRUE(f.skins.empty());
	// nor does a symbol dropped after it has gone
	f.editor.Open(k_Creature, {});
	f.OverThePlace();
	EXPECT_NO_THROW(f.editor.Drop(9, k_Green));
	EXPECT_TRUE(f.skins.empty());
}

// From the Players page the editor shows a body of its own, which wears the player's creature's tattoos from the start,
// the masks made again from the creature's block; each change goes into both, and the body goes as the editor closes
// (docs/wiki/creature/tattoos.md#the-tattoo-editor-from-the-players-page)
TEST(TattooEditorSystem, FromThePlayersPageTheBodyShownWearsThePlayersTattoosAndGoesAsItCloses)
{
	Fixture f;
	f.skins.at(k_Creature).at(2) = {.design = 3, .site = 1, .colour = k_Green};
	f.skins.emplace(k_Shown, Slots {});
	f.editor.OpenFromMenu(k_Creature, k_Shown);
	EXPECT_TRUE(f.editor.IsOpen());
	EXPECT_EQ(f.editor.GetCreature(), k_Creature);
	EXPECT_EQ(f.editor.GetShown(), k_Shown);
	EXPECT_EQ(f.skins.at(k_Shown), f.skins.at(k_Creature));
	EXPECT_EQ(f.masks, "PR");
	f.OverThePlace();
	ASSERT_TRUE(f.editor.Drop(9, k_Green));
	EXPECT_EQ(f.skins.at(k_Creature).at(0).design, 9);
	EXPECT_EQ(f.skins.at(k_Shown).at(0).design, 9);
	f.editor.Close();
	EXPECT_FALSE(f.editor.IsOpen());
	EXPECT_FALSE(f.editor.GetShown().has_value());
	EXPECT_FALSE(f.skins.contains(k_Shown));
	EXPECT_EQ(f.skins.at(k_Creature).at(0).design, 9);
}

// With no creature the tattoos start with none and go on the body shown only; Cancel puts nothing anywhere and the body
// goes
TEST(TattooEditorSystem, FromThePlayersPageWithNoCreatureOnlyTheBodyShownTakesTheTattoos)
{
	Fixture f;
	f.skins.emplace(k_Shown, Slots {});
	f.editor.OpenFromMenu(std::nullopt, k_Shown);
	EXPECT_FALSE(f.editor.GetCreature().has_value());
	EXPECT_EQ(f.editor.GetSession().slots, Slots {});
	f.OverThePlace();
	ASSERT_TRUE(f.editor.Drop(9, k_Green));
	EXPECT_EQ(f.skins.at(k_Shown).at(0).design, 9);
	EXPECT_EQ(f.skins.at(k_Creature), Slots {});
	f.editor.Cancel();
	EXPECT_FALSE(f.editor.IsOpen());
	EXPECT_FALSE(f.skins.contains(k_Shown));
	EXPECT_EQ(f.skins.at(k_Creature), Slots {});
}

// The Players page's editor starts from the view the editor last had, at first the menu's own
TEST(TattooEditorSystem, FromThePlayersPageTheViewIsTheOneTheEditorLastHad)
{
	Fixture f;
	f.skins.emplace(k_Shown, Slots {});
	f.editor.OpenFromMenu(std::nullopt, k_Shown);
	EXPECT_EQ(f.editor.GetView().eye, creature_tattoo_editor::k_MenuEye);
	EXPECT_EQ(f.editor.GetView().focus, creature_tattoo_editor::k_MenuFocus);
	f.editor.Close();
	const creature_tattoo_editor::Orbit view {.eye = {10.0f, 5.0f, 0.0f}, .focus = {0.0f, 1.0f, 0.0f}};
	f.editor.Open(k_Creature, view);
	f.editor.Close();
	f.skins.emplace(k_Shown, Slots {});
	f.editor.OpenFromMenu(std::nullopt, k_Shown);
	EXPECT_EQ(f.editor.GetView().eye, view.eye);
}

TEST(TattooEditorSystem, ThePlaceOnTheCopyUnderThePointerIsFoundOnItsPose)
{
	// The creature room's copy has one place, on a triangle its pose moves 10 down the view and 1 to the right: the
	// pointer finds it where the pose puts it, not where its triangle is in the mesh
	std::array<std::optional<creature::CreatureRig::TattooPoint>, creature_tattoo::k_SlotCount> points {};
	creature::CreatureRig::TattooPoint point {.vertices = {}, .bones = {0, 0, 0}, .u = 0.0f, .v = 0.0f};
	for (auto& vertices : point.vertices)
	{
		vertices = {glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f), glm::vec3(1.0f, 0.0f, 0.0f)};
	}
	points.at(4) = point;
	const std::vector bones {glm::translate(glm::mat4(1.0f), {1.0f, 0.0f, 10.0f})};
	// A view down z from the origin, 640 by 480, whose w is the depth
	glm::mat4 alongZ(0.0f);
	alongZ[0][0] = 1.0f;
	alongZ[1][1] = 1.0f;
	alongZ[2][2] = 1.0f;
	alongZ[2][3] = 1.0f;
	const creature_tattoo_editor::SiteView view {
	    .eye = glm::vec3(0.0f), .worldToClip = alongZ, .nearPlane = 1.0f, .screenSize = {640, 480}};
	const auto sites =
	    creature_tattoo_editor::SitesOnScreen(creature::PosedTattooPoints(points, {}, bones, glm::mat4(1.0f)), view);

	Fixture f;
	f.editor.Open(k_Creature, {});
	// (1, 0, 10) is at (1 / 10 + 1) 320 across and half way down
	f.editor.Hover(sites, {352, 240});
	EXPECT_EQ(f.editor.GetHoveredSite(), 4);
	EXPECT_EQ(f.editor.GetHoveredPoint(), glm::ivec2(352, 240));
	ASSERT_TRUE(f.editor.Drop(9, k_Green));
	EXPECT_EQ(f.skins.at(k_Creature).at(0).site, 4);
	// Where its triangle is in the mesh, at the middle of the screen, there is nothing more than 64 pixels away
	f.editor.Hover(sites, {320 - 33, 240});
	EXPECT_EQ(f.editor.GetHoveredSite(), std::nullopt);
}

TEST(TattooEditorSystem, WithoutACopyThePointerIsOverNoPlace)
{
	Fixture f;
	f.editor.Open(k_Creature, {});
	f.OverThePlace();
	ASSERT_EQ(f.editor.GetHoveredSite(), 4);
	// The room has no copy: no places this frame
	f.editor.Hover({}, {400, 300});
	EXPECT_EQ(f.editor.GetHoveredSite(), std::nullopt);
	EXPECT_EQ(f.editor.GetHoveredPoint(), std::nullopt);
	EXPECT_FALSE(f.editor.Drop(9, k_Green));
	EXPECT_EQ(f.skins.at(k_Creature).at(0).site, creature_tattoo::k_NoSite);
}

// Each drop, over a place or not, paints the creatures again at once, as the game does on every drop: also while the
// world stands still inside the temple, where the frame's own painting does not run; so does a lift and a cancel
TEST(TattooEditorSystem, EveryDropLiftAndCancelPaintsTheSkinAgainAtOnce)
{
	Fixture f;
	f.editor.Open(k_Creature, {});
	f.AwayFromIt();
	static_cast<void>(f.editor.Drop(9, k_Green));
	EXPECT_EQ(f.repaints, 1);
	f.OverThePlace();
	ASSERT_TRUE(f.editor.Drop(9, k_Green));
	EXPECT_EQ(f.repaints, 2);
	ASSERT_TRUE(f.editor.Lift().has_value());
	EXPECT_EQ(f.repaints, 3);
	f.editor.Cancel();
	EXPECT_EQ(f.repaints, 4);
}
