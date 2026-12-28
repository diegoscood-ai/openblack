/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "ModGroundOverlay.h"

#include <cmath>

#include <algorithm>
#include <array>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <LNDFile.h>
#include <fmt/format.h>
#include <glm/geometric.hpp>
#include <glm/vec4.hpp>
#include <imgui.h>

#include "3D/LandIslandInterface.h"
#include "Camera/Camera.h"
#include "ECS/Systems/ModScriptsInterface.h"
#include "ECS/TerrainMaterial.h"
#include "EngineConfig.h"
#include "Locator.h"
#include "ModGround.h"
#include "ModLoaderStatus.h"
#include "ModNatureLand.h"
#include "ModSdk/ModSdkScripts.h"

using namespace openblack;

namespace
{
/// A map cell is 10 of the game's units across
constexpr float k_CellSize = 10.0f;
/// The cells drawn either side of the focus's, and those named
constexpr int k_DrawnReach = 6;
constexpr int k_NamedReach = 3;
/// How far above the land the overlay lies, so the land does not hide it
constexpr float k_AboveTheLand = 0.2f;

/// The cells drawn either side of the focus's in the words' views, wider to walk a land by
constexpr int k_WordsReach = 12;
/// The colours' see-through, of 255
constexpr uint32_t k_SeeThrough = 140;

constexpr uint32_t Rgba(uint32_t red, uint32_t green, uint32_t blue)
{
	return red | (green << 8U) | (blue << 16U) | (k_SeeThrough << 24U);
}

/// A ground's name, or its number for one the game has not (the Japanese skirmish land's 7967)
std::string GroundName(uint32_t material)
{
	return material < k_ModSdkGrounds.size() ? std::string(k_ModSdkGrounds.at(material)) : fmt::format("ground {}", material);
}
} // namespace

mod_nature_land::MaterialWord debug::mod_ground_overlay::WordsOfCell(const mod_ground::DrawnMaterials& drawn,
                                                                     std::span<const mod_nature_land::MaterialWord> words)
{
	return mod_nature_land::WordsDrawnMost(drawn, words);
}

uint32_t debug::mod_ground_overlay::BiomeColour(int8_t biome)
{
	// meadow, forest, jungle, savanna, desert, beach, mountain, snow, volcanic (k_ModSdkBiomeWords' order)
	constexpr std::array<uint32_t, 9> k_Colours = {Rgba(120, 220, 80),  Rgba(30, 120, 40),   Rgba(0, 170, 120),
	                                               Rgba(220, 190, 70),  Rgba(240, 150, 40),  Rgba(250, 235, 160),
	                                               Rgba(140, 130, 120), Rgba(245, 250, 255), Rgba(200, 30, 30)};
	return biome >= 0 && static_cast<size_t>(biome) < k_Colours.size() ? k_Colours.at(static_cast<size_t>(biome))
	                                                                   : Rgba(128, 128, 128);
}

uint32_t debug::mod_ground_overlay::GroundColour(int8_t ground)
{
	// grass, sand, rock, mud, snow, ice, soil, water (k_ModSdkGroundWords' order)
	constexpr std::array<uint32_t, 8> k_Colours = {Rgba(60, 200, 60),  Rgba(240, 220, 130), Rgba(110, 110, 110),
	                                               Rgba(110, 80, 50),  Rgba(255, 255, 255), Rgba(160, 220, 255),
	                                               Rgba(150, 100, 60), Rgba(40, 90, 220)};
	return ground >= 0 && static_cast<size_t>(ground) < k_Colours.size() ? k_Colours.at(static_cast<size_t>(ground))
	                                                                     : Rgba(128, 128, 128);
}

debug::mod_ground_overlay::CellColours debug::mod_ground_overlay::ColoursOf(WordsView view, mod_nature_land::MaterialWord words)
{
	switch (view)
	{
	case WordsView::Biome:
		return {.fill = BiomeColour(words.biome)};
	case WordsView::Ground:
		return {.fill = GroundColour(words.ground)};
	case WordsView::Both:
		return {.fill = BiomeColour(words.biome), .stripes = GroundColour(words.ground)};
	case WordsView::Off:
		break;
	}
	return {};
}

namespace
{
/// The words' legend: each biome's and ground's colour and word, and how many of the cells drawn have none
void DrawLegend(debug::mod_ground_overlay::WordsView view, size_t cells, size_t withoutWords)
{
	using debug::mod_ground_overlay::WordsView;
	ImGui::SetNextWindowBgAlpha(0.8f);
	if (!ImGui::Begin("Land words", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing))
	{
		ImGui::End();
		return;
	}
	const auto swatch = [](uint32_t colour, const char* word) {
		const ImVec4 rgba(static_cast<float>(colour & 0xFFU) / 255.0f, static_cast<float>((colour >> 8U) & 0xFFU) / 255.0f,
		                  static_cast<float>((colour >> 16U) & 0xFFU) / 255.0f, 1.0f);
		ImGui::ColorButton(word, rgba, ImGuiColorEditFlags_NoTooltip, ImVec2(14.0f, 14.0f));
		ImGui::SameLine();
		ImGui::TextUnformatted(word);
	};
	if (view != WordsView::Ground)
	{
		ImGui::TextUnformatted(view == WordsView::Both ? "Biome (fill)" : "Biome");
		for (size_t i = 0; i < k_ModSdkBiomeWords.size(); ++i)
		{
			swatch(debug::mod_ground_overlay::BiomeColour(static_cast<int8_t>(i)), k_ModSdkBiomeWords.at(i).word);
		}
	}
	if (view != WordsView::Biome)
	{
		ImGui::TextUnformatted(view == WordsView::Both ? "Ground (stripes)" : "Ground");
		for (size_t i = 0; i < k_ModSdkGroundWords.size(); ++i)
		{
			swatch(debug::mod_ground_overlay::GroundColour(static_cast<int8_t>(i)), k_ModSdkGroundWords.at(i).word);
		}
	}
	swatch(debug::mod_ground_overlay::BiomeColour(-1), "no word");
	ImGui::Text("Cells drawn: %zu, without words: %zu", cells, withoutWords);
	ImGui::End();
}

/// Where a material's words came from, for the names
const char* SourceOf(ecs::systems::ModScriptsInterface::WordsSource source)
{
	using Source = ecs::systems::ModScriptsInterface::WordsSource;
	switch (source)
	{
	case Source::Name:
		return "renamed";
	case Source::ModKey:
		return "a mod's";
	case Source::LibraryDefault:
		return "default";
	case Source::Type:
		break;
	}
	return "its type";
}
} // namespace

debug::mod_ground_overlay::WideView debug::mod_ground_overlay::WideViewOf(float eyeToFocus, int landCells, int nearReach)
{
	constexpr float k_ViewShare = 2.5f;
	constexpr int k_MostSquaresASide = 24;
	const auto wanted = static_cast<int>(std::ceil(std::max(eyeToFocus, 0.0f) * k_ViewShare / k_CellSize));
	const int reach = std::clamp(wanted, nearReach, std::max(landCells, nearReach));
	const int step = std::max(1, (reach + k_MostSquaresASide - 1) / k_MostSquaresASide);
	return {.reach = reach, .step = step};
}

void debug::mod_ground_overlay::Draw()
{
	const auto& config = Locator::config::value();
	const auto view = static_cast<WordsView>(std::min<int>(config.modLandWords, static_cast<int>(WordsView::Both)));
	if ((!config.showModGround && view == WordsView::Off) || !Locator::modLoader::has_value() ||
	    !Locator::terrainSystem::has_value() || !Locator::camera::has_value())
	{
		return;
	}
	// the land's materials' words, as the plants read them (and where each came from, for the names)
	std::span<const ecs::systems::ModScriptsInterface::MaterialWords> resolved;
	if (Locator::modScripts::has_value())
	{
		resolved = Locator::modScripts::value().MaterialWordsOfLand();
	}
	std::vector<mod_nature_land::MaterialWord> words(resolved.size());
	std::ranges::transform(resolved, words.begin(), [](const auto& material) {
		return mod_nature_land::MaterialWord {.biome = static_cast<int8_t>(material.biomeWordIndex),
		                                      .ground = static_cast<int8_t>(material.groundWordIndex)};
	});
	size_t cellsDrawn = 0;
	size_t withoutWords = 0;
	const auto& island = Locator::terrainSystem::value();
	const auto& camera = Locator::camera::value();
	const auto focus = camera.GetFocus();
	glm::u16vec2 centre {};
	if (!mod_ground::CellOf(focus.x, focus.z, island.GetCellsPerSide(), centre))
	{
		return;
	}
	const auto display = ImGui::GetIO().DisplaySize;
	const glm::vec4 viewport {0.0f, 0.0f, display.x, display.y};
	auto* list = ImGui::GetBackgroundDrawList();
	const auto project = [&](glm::vec2 point) -> std::optional<ImVec2> {
		glm::vec3 screen;
		if (!camera.ProjectWorldToScreen({point.x, island.GetDrawnHeightAt(point) + k_AboveTheLand, point.y}, viewport, screen))
		{
			return std::nullopt;
		}
		return ImVec2(screen.x, screen.y);
	};
	const bool named = config.showModGroundNames;
	int reach = view != WordsView::Off ? k_WordsReach : k_DrawnReach;
	// over the whole view: a square stands for `step` cells a side, coloured by its middle cell's words
	int step = 1;
	if (view != WordsView::Off && config.modLandWordsWide)
	{
		const auto wide = WideViewOf(glm::distance(camera.GetOrigin(), focus), island.GetCellsPerSide(), k_WordsReach);
		reach = wide.reach;
		step = wide.step;
	}
	const auto cellSpan = k_CellSize * static_cast<float>(step);
	for (int dz = -reach; dz <= reach; dz += step)
	{
		for (int dx = -reach; dx <= reach; dx += step)
		{
			const int x = centre.x + dx;
			const int z = centre.y + dz;
			if (x < 0 || z < 0 || x > 0xFFFF || z > 0xFFFF)
			{
				continue;
			}
			const glm::u16vec2 cell(static_cast<uint16_t>(x), static_cast<uint16_t>(z));
			if (!ecs::terrain_material::HasLandBlock(cell))
			{
				continue;
			}
			// the ground the plants read, the game's own reading of the cell
			const auto material = ecs::terrain_material::PeekAtCell(cell);
			const auto family = mod_ground::FamilyOf(material);
			// (a square of `step` cells around the cell, which stands for them)
			const glm::vec2 corner(static_cast<float>(x - (step / 2)) * k_CellSize,
			                       static_cast<float>(z - (step / 2)) * k_CellSize);
			// a little inside the cell's edges, so neighbours of one family still show their cells
			constexpr float k_Inset = 0.4f;
			const auto a = project(corner + glm::vec2(k_Inset, k_Inset));
			const auto b = project(corner + glm::vec2(cellSpan - k_Inset, k_Inset));
			const auto c = project(corner + glm::vec2(cellSpan - k_Inset, cellSpan - k_Inset));
			const auto d = project(corner + glm::vec2(k_Inset, cellSpan - k_Inset));
			if (!a || !b || !c || !d)
			{
				continue;
			}
			const auto& landCell = island.GetCell(cell);
			// the two materials the land draws the cell with, as the plants read them
			const auto drawn =
			    mod_ground::DrawnOf(landCell,
			                        mod_ground::DrawnEntry(island.GetCellAltitude(landCell),
			                                               Locator::terrainSystem::value().GetNoise(glm::u8vec2(cell))),
			                        island.GetCountries(), island.GetMaterialInfo());
			const auto cellWords = WordsOfCell(drawn, words);
			if (view != WordsView::Off)
			{
				const auto colours = ColoursOf(view, cellWords);
				list->AddQuadFilled(*a, *b, *c, *d, colours.fill);
				// the ground's word in stripes across the cell, every 2 m along x
				if (colours.stripes.has_value() && step == 1)
				{
					constexpr float k_Stripe = 2.0f;
					for (float along = k_Inset; along < k_CellSize - k_Inset; along += k_Stripe)
					{
						const auto from = project(corner + glm::vec2(along, k_Inset));
						const auto to = project(corner + glm::vec2(along + (k_Stripe * 0.5f), k_CellSize - k_Inset));
						if (from && to)
						{
							list->AddLine(*from, *to, *colours.stripes, 3.0f);
						}
					}
				}
				++cellsDrawn;
				withoutWords += cellWords.biome < 0 && cellWords.ground < 0 ? 1U : 0U;
			}
			else
			{
				list->AddQuadFilled(*a, *b, *c, *d, family.colour);
			}
			if (!named || step > 1 || std::abs(dx) > k_NamedReach || std::abs(dz) > k_NamedReach)
			{
				continue;
			}
			const auto flags = mod_ground::FlagsOf(landCell);
			const auto ambient = (flags >> k_ModSdkAmbientShift) & 0xFU;
			// in the words' views, each drawn material's words and where they came from
			if (view != WordsView::Off)
			{
				const auto wordsText = [&](const std::optional<size_t>& index) -> std::string {
					if (!index.has_value() || *index >= resolved.size())
					{
						return "none";
					}
					const auto& material = resolved[*index];
					const auto word = [](int index, const auto& list) {
						return index >= 0 && static_cast<size_t>(index) < list.size() ? std::string(list.at(index).word)
						                                                              : std::string("-");
					};
					return fmt::format("{} {} ({})", word(material.biomeWordIndex, k_ModSdkBiomeWords),
					                   word(material.groundWordIndex, k_ModSdkGroundWords), SourceOf(material.source));
				};
				const auto text = fmt::format("{:.0f}% {}\n{:.0f}% {}", drawn.firstShare * 100.0f, wordsText(drawn.firstIndex),
				                              (1.0f - drawn.firstShare) * 100.0f, wordsText(drawn.secondIndex));
				if (const auto middle = project(corner + glm::vec2(k_CellSize * 0.5f)))
				{
					const auto size = ImGui::CalcTextSize(text.c_str());
					const ImVec2 at(middle->x - (size.x * 0.5f), middle->y - (size.y * 0.5f));
					list->AddText(ImVec2(at.x + 1.0f, at.y + 1.0f), IM_COL32(0, 0, 0, 255), text.c_str());
					list->AddText(at, IM_COL32(255, 255, 255, 255), text.c_str());
				}
				continue;
			}
			const auto text = fmt::format(
			    "{} ({})\n{}{}{}\ndrawn {}{} {:.0f}% + {}{} {:.0f}%", GroundName(material), family.name,
			    ambient < k_ModSdkAmbients.size() ? k_ModSdkAmbients.at(ambient) : "?",
			    (flags & k_ModSdkGroundWater) != 0 ? ", water" : "", (flags & k_ModSdkGroundCoast) != 0 ? ", coast" : "",
			    GroundName(drawn.first), mod_nature_land::GreenGround(drawn.firstColour) ? " (green)" : "",
			    drawn.firstShare * 100.0f, GroundName(drawn.second),
			    mod_nature_land::GreenGround(drawn.secondColour) ? " (green)" : "", (1.0f - drawn.firstShare) * 100.0f);
			if (const auto middle = project(corner + glm::vec2(k_CellSize * 0.5f)))
			{
				const auto size = ImGui::CalcTextSize(text.c_str());
				const ImVec2 at(middle->x - (size.x * 0.5f), middle->y - (size.y * 0.5f));
				list->AddText(ImVec2(at.x + 1.0f, at.y + 1.0f), IM_COL32(0, 0, 0, 255), text.c_str());
				list->AddText(at, IM_COL32(255, 255, 255, 255), text.c_str());
			}
		}
	}
	if (view != WordsView::Off)
	{
		DrawLegend(view, cellsDrawn, withoutWords);
	}
}
