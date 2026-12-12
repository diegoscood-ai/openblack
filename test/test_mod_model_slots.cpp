/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "3D/ModModelSlots.h"

using namespace openblack::mod_model;

namespace
{
/// A cart made in the test: two loads in Place_1, a roof with its fabric, the cart itself
ModelCopy Cart()
{
	ModelCopy cart;
	const auto submesh = [](std::string name, std::vector<std::string> path) {
		return ModelCopy::Submesh {.name = std::move(name),
		                           .path = std::move(path),
		                           .primitives = {ModelCopy::Primitive {.image = 0, .material = "Cart"}}};
	};
	cart.submeshes = {submesh("Barrel_A_P1", {"Cart_Root", "Cargo", "Place_1", "Barrel_A_P1"}),
	                  submesh("Chest_A_P1", {"Cart_Root", "Cargo", "Place_1", "Chest_A_P1"}),
	                  submesh("Roof_System", {"Cart_Root", "Roof_System"}),
	                  submesh("Roof_Fabric", {"Cart_Root", "Roof_System", "Roof_Fabric"}),
	                  submesh("Cart_Empty", {"Cart_Root", "Cart_Empty"})};
	cart.materials = {{.name = "Cart", .image = 0},
	                  {.name = "Roof_Celtic", .image = 3, .colour = {1, 2, 3, 4}},
	                  {.name = "Roof_Norse", .image = 4}};
	cart.objects["Roof_Fabric"] = {"Roof_Celtic", "Roof_Norse"};
	return cart;
}

std::vector<std::string> NamesOf(const ModelCopy& model)
{
	std::vector<std::string> names;
	for (const auto& submesh : model.submeshes)
	{
		names.push_back(submesh.name);
	}
	return names;
}
} // namespace

TEST(ModModelSlots, ASlotIsANodeWithChildrenAndItsChildrenAreItsChoices)
{
	const auto cart = Cart();
	EXPECT_TRUE(IsSlot(cart, "Place_1"));
	EXPECT_TRUE(IsSlot(cart, "Roof_System"));
	EXPECT_FALSE(IsSlot(cart, "Barrel_A_P1"));
	EXPECT_FALSE(IsSlot(cart, "Place_9"));
	EXPECT_TRUE(IsChoice(cart, "Place_1", "Chest_A_P1"));
	EXPECT_TRUE(IsChoice(cart, "Place_1", ""));
	EXPECT_FALSE(IsChoice(cart, "Place_1", "Roof_Fabric"));
}

TEST(ModModelSlots, AnObjectTakesTheMaterialsItsCatalogGivesIt)
{
	const auto cart = Cart();
	EXPECT_TRUE(TakesMaterial(cart, "Roof_Fabric", "Roof_Norse"));
	EXPECT_FALSE(TakesMaterial(cart, "Roof_Fabric", "Cart"));
	// with no catalog entry, any of the model's
	EXPECT_TRUE(TakesMaterial(cart, "Cart_Empty", "Roof_Celtic"));
	EXPECT_FALSE(TakesMaterial(cart, "Cart_Empty", "Gold"));
	EXPECT_FALSE(TakesMaterial(cart, "Nothing", "Cart"));
}

TEST(ModModelSlots, TheChoicesMakeTheirModel)
{
	const auto cart = Cart();
	EXPECT_EQ(NamesOf(Compose(cart, {})), NamesOf(cart));
	const Choices chest {.slots = {{"Place_1", "Chest_A_P1"}}, .materials = {{"Roof_Fabric", "Roof_Celtic"}}};
	const auto composed = Compose(cart, chest);
	EXPECT_EQ(NamesOf(composed), (std::vector<std::string> {"Chest_A_P1", "Roof_System", "Roof_Fabric", "Cart_Empty"}));
	EXPECT_EQ(composed.submeshes[2].primitives[0].image, 3u);
	EXPECT_EQ(composed.submeshes[2].primitives[0].colour[3], 4);
	EXPECT_EQ(composed.submeshes[1].primitives[0].image, 0u);
	// none of a slot's children: its own node stays
	const auto bare = Compose(cart, {.slots = {{"Roof_System", ""}, {"Place_1", ""}}});
	EXPECT_EQ(NamesOf(bare), (std::vector<std::string> {"Roof_System", "Cart_Empty"}));
	// the same choices, the same name; others, another
	EXPECT_EQ(ComposedName("m:meshes/cart", chest), ComposedName("m:meshes/cart", chest));
	EXPECT_NE(ComposedName("m:meshes/cart", chest), ComposedName("m:meshes/cart", {}));
	EXPECT_EQ(ComposedName("m:meshes/cart", {}).substr(0, 14), "m:meshes/cart#");
	// its plain data points into it
	const auto view = ViewOf(composed);
	EXPECT_EQ(view.model.submeshCount, 4u);
	EXPECT_EQ(view.model.submeshes[0].primitiveCount, 1u);
}
