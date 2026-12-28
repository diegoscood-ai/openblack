/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#include "HabitatView.h"

#include <cmath>

#include <algorithm>
#include <array>
#include <optional>
#include <string>

#include <glm/common.hpp>
#include <glm/geometric.hpp>
#include <glm/vec3.hpp>
#include <glm/vec4.hpp>
#include <imgui.h>

#include "3D/LandIslandInterface.h"
#include "Camera/Camera.h"
#include "ECS/Components/Stream.h"
#include "ECS/Registry.h"
#include "ECS/Systems/LandMapsInterface.h"
#include "ECS/Systems/ModScriptsInterface.h"
#include "EngineConfig.h"
#include "Locator.h"
#include "ModGrass.h"
#include "ModHabitat.h"
#include "ModHabitatLand.h"
#include "ModLoaderStatus.h"
#include "ModNatureGround.h"

using namespace openblack;
using namespace openblack::debug::habitat_view;
namespace habitat = openblack::mod_habitat;
namespace ground = openblack::mod_nature::ground;

namespace
{
/// How far above the land the view lies, so the land does not hide it
constexpr float k_AboveTheLand = 0.25f;
/// The texels drawn either side of the focus's up close (120 m), and the most squares a side over a wide view
constexpr int k_NearReach = 24;
constexpr int k_MostSquaresASide = 160;
/// The building view's finer squares (a quarter of a texel) within this many texels of the focus, so the soft edge shows
constexpr int k_FineReach = 10;
/// The reeds' band, for the coast view: within this many metres of fresh water
constexpr float k_ReedsBand = 4.0f;
/// The outcome's colours: the catch-all's, then each liked row's
constexpr std::array<glm::vec3, 4> k_RowColours {glm::vec3(110.0f, 200.0f, 60.0f), glm::vec3(40.0f, 150.0f, 230.0f),
                                                 glm::vec3(240.0f, 150.0f, 40.0f), glm::vec3(170.0f, 70.0f, 220.0f)};
/// The colours' see-through, of 255
constexpr uint32_t k_SeeThrough = 150;

uint32_t Rgba(float red, float green, float blue, uint32_t alpha = k_SeeThrough)
{
	const auto byte = [](float v) { return static_cast<uint32_t>(std::clamp(v, 0.0f, 255.0f)); };
	return byte(red) | (byte(green) << 8U) | (byte(blue) << 16U) | (alpha << 24U);
}

uint32_t Ramp(float t, glm::vec3 from, glm::vec3 to, uint32_t alpha = k_SeeThrough)
{
	const auto c = glm::mix(from, to, std::clamp(t, 0.0f, 1.0f));
	return Rgba(c.r, c.g, c.b, alpha);
}
} // namespace

int debug::habitat_view::ContourOf(float value, float step)
{
	return step > 0.0f ? static_cast<int>(std::floor(value / step)) : 0;
}

View::View()
    : _habitat(std::make_unique<habitat::LandHabitat>())
{
}

View::~View() = default;

float View::NotBuiltAt(glm::vec2 point) const
{
	const glm::ivec2 tile(static_cast<int>(std::floor(point.x / 160.0f)), static_cast<int>(std::floor(point.y / 160.0f)));
	float nearest = habitat::k_BuiltReach;
	float bare = 1.0f;
	for (int dx = -1; dx <= 1; ++dx)
	{
		for (int dz = -1; dz <= 1; ++dz)
		{
			const auto at = tile + glm::ivec2(dx, dz);
			nearest = std::min(nearest, habitat::DistanceToNearest(point, _habitat->BuiltOver(at), habitat::k_BuiltReach));
			const auto path = habitat::NearestPathOf(point, _habitat->PathsOver(at), habitat::k_BuiltReach);
			bare = std::min(bare, habitat::NotPathOf(path.metres, path.strength));
		}
	}
	return habitat::NotBuiltOf(nearest) * bare;
}

void View::Draw()
{
	const auto& config = Locator::config::value();
	const auto show = static_cast<Show>(std::clamp(config.modHabitat, 0, static_cast<int>(Show::Coast)));
	if (show == Show::Off || !Locator::modLoader::has_value() || !Locator::terrainSystem::has_value() ||
	    !Locator::landMaps::has_value() || !Locator::camera::has_value())
	{
		return;
	}
	// the map up to date; the coast fade kept for the texels it made again
	const auto made = _habitat->Update();
	if (!_habitat->Ready())
	{
		return;
	}
	const auto& map = _habitat->GetMap();
	if (_coast.size() != static_cast<size_t>(map.side) * static_cast<size_t>(map.side))
	{
		_coast.assign(static_cast<size_t>(map.side) * static_cast<size_t>(map.side), 255);
	}
	if (!made.empty())
	{
		const auto sources = _habitat->Sources();
		for (const auto& rect : made)
		{
			for (int x = rect.least.x; x <= rect.most.x; ++x)
			{
				for (int z = rect.least.y; z <= rect.most.y; ++z)
				{
					const glm::vec2 centre((static_cast<float>(x) + 0.5f) * habitat::k_TexelMetres,
					                       (static_cast<float>(z) + 0.5f) * habitat::k_TexelMetres);
					_coast[(static_cast<size_t>(x) * static_cast<size_t>(map.side)) + static_cast<size_t>(z)] =
					    habitat::ShareByte(ground::ShoreAt(sources, centre));
				}
			}
		}
	}
	const auto coastOf = [&](int x, int z) {
		return static_cast<float>(_coast[(static_cast<size_t>(x) * static_cast<size_t>(map.side)) + static_cast<size_t>(z)]) /
		       255.0f;
	};
	const auto& island = Locator::terrainSystem::value();
	const auto& maps = Locator::landMaps::value().Maps();
	const auto& camera = Locator::camera::value();
	const auto focus = camera.GetFocus();
	const glm::ivec2 centre(static_cast<int>(std::floor(focus.x / habitat::k_TexelMetres)),
	                        static_cast<int>(std::floor(focus.z / habitat::k_TexelMetres)));
	const auto wanted = static_cast<int>(std::ceil(glm::distance(camera.GetOrigin(), focus) * 2.5f / habitat::k_TexelMetres));
	const int reach = std::clamp(wanted, k_NearReach, std::max(map.side, k_NearReach));
	const int step = std::max(1, ((2 * reach) + k_MostSquaresASide - 1) / k_MostSquaresASide);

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
	struct Square
	{
		float value {0.0f};
		bool drawn {false};
	};
	const int across = (2 * reach / step) + 1;
	std::vector<Square> squares(static_cast<size_t>(across) * static_cast<size_t>(across));
	float contourStep = 0.0f;
	switch (show)
	{
	case Show::Fresh:
	case Show::Sea:
	case Show::Slope:
		contourStep = 5.0f;
		break;
	case Show::Fertility:
		contourStep = 0.1f;
		break;
	default:
		break;
	}
	// the grass's liked rows' likes, as the mods' scripts imported them
	std::vector<habitat::Likes> liked;
	// and the player's slope setting
	float slopeStrength = habitat::k_DefaultSlopeStrength;
	if (Locator::modScripts::has_value())
	{
		if (const auto* grass = Locator::modScripts::value().GrassOfMods(); grass != nullptr)
		{
			slopeStrength = grass->slopeStrength;
			for (const auto& row : grass->liked)
			{
				liked.push_back(row.row.likes);
			}
		}
	}
	size_t band = 0;
	size_t bandThinned = 0;
	size_t reedsSquares = 0;
	size_t landSquares = 0;
	size_t bareBySlope = 0;
	size_t bareBySand = 0;
	size_t bareByBuildings = 0;
	size_t bareByPaint = 0;
	for (int i = 0; i < across; ++i)
	{
		for (int j = 0; j < across; ++j)
		{
			const int x = centre.x - reach + (i * step);
			const int z = centre.y - reach + (j * step);
			if (x < 0 || z < 0 || x >= map.side || z >= map.side)
			{
				continue;
			}
			const auto texel = habitat::TexelAt(map, x, z);
			auto& square = squares[(static_cast<size_t>(i) * static_cast<size_t>(across)) + static_cast<size_t>(j)];
			square.drawn = true;
			uint32_t colour = 0;
			switch (show)
			{
			case Show::Outcome:
			{
				// the cover, and the liked rows' shares of it in their order (the grass's own rows), the catch-all the rest
				const float cover = habitat::CoverOf(texel, slopeStrength);
				const auto shares = habitat::SharesOf(texel, liked);
				float likedShare = 0.0f;
				glm::vec3 grass(0.0f);
				for (size_t r = 0; r < liked.size() && r < shares.size(); ++r)
				{
					grass += k_RowColours.at(r + 1) * shares.at(r);
					likedShare += shares.at(r);
				}
				grass += k_RowColours.at(0) * (1.0f - likedShare);
				reedsSquares += likedShare * cover > 0.5f ? 1U : 0U;
				// on land the grass grows on today (past the coast fade), why a square is bare
				if (coastOf(x, z) >= 0.99f)
				{
					++landSquares;
					if (cover < 0.1f)
					{
						bareBySlope += habitat::SlopeCoverOf(texel.slope, slopeStrength) < 0.1f ? 1U : 0U;
						bareBySand += habitat::NotSandOf(texel.sand) < 0.1f ? 1U : 0U;
						bareByBuildings += habitat::NotBuiltOf(texel.built) < 0.1f ? 1U : 0U;
						bareByPaint += texel.vegetation < 0.1f ? 1U : 0U;
					}
				}
				const auto c = glm::mix(glm::vec3(255.0f), grass, cover);
				colour = Rgba(c.r, c.g, c.b);
				break;
			}
			case Show::Fresh:
			case Show::Sea:
				square.value = show == Show::Fresh ? texel.fresh : texel.sea;
				colour = Ramp(square.value / habitat::k_MostMetres, glm::vec3(20.0f, 60.0f, 255.0f),
				              glm::vec3(255.0f, 240.0f, 180.0f));
				break;
			case Show::Fertility:
				square.value = texel.fertility;
				colour = Ramp(texel.fertility, glm::vec3(150.0f, 100.0f, 50.0f), glm::vec3(60.0f, 210.0f, 60.0f));
				break;
			case Show::Slope:
				square.value = texel.slope;
				colour = Ramp(1.0f - habitat::SlopeCoverOf(texel.slope, slopeStrength), glm::vec3(60.0f, 200.0f, 60.0f),
				              glm::vec3(230.0f, 40.0f, 30.0f));
				break;
			case Show::Buildings:
				// the footprints, fields and paths together, as the cover takes them
				colour = Rgba(230.0f, 30.0f, 30.0f,
				              static_cast<uint32_t>((1.0f - (habitat::NotBuiltOf(texel.built) *
				                                             habitat::NotPathOf(texel.path, texel.pathStrength))) *
				                                    200.0f));
				break;
			case Show::Coast:
			{
				// the coast fade the grass keeps off the water by (vs_grass.sc), and in the reeds' band where it thins them
				const float keep = glm::smoothstep(0.8f, 1.0f, coastOf(x, z));
				if (texel.fresh <= k_ReedsBand && step == 1)
				{
					++band;
					bandThinned += keep < 1.0f ? 1U : 0U;
				}
				colour = texel.fresh <= k_ReedsBand && keep < 1.0f
				             ? Ramp(keep, glm::vec3(230.0f, 30.0f, 230.0f), glm::vec3(255.0f, 200.0f, 255.0f))
				             : Rgba(20.0f, 60.0f, 255.0f, static_cast<uint32_t>((1.0f - keep) * 200.0f));
				break;
			}
			case Show::Off:
				break;
			}
			const glm::vec2 corner(static_cast<float>(x) * habitat::k_TexelMetres,
			                       static_cast<float>(z) * habitat::k_TexelMetres);
			const float span = habitat::k_TexelMetres * static_cast<float>(step);
			// the building view's soft edge, in quarter texels near the focus
			if (show == Show::Buildings && step == 1 && std::abs(x - centre.x) <= k_FineReach &&
			    std::abs(z - centre.y) <= k_FineReach)
			{
				constexpr int k_Fine = 4;
				const float fine = habitat::k_TexelMetres / k_Fine;
				for (int fi = 0; fi < k_Fine; ++fi)
				{
					for (int fj = 0; fj < k_Fine; ++fj)
					{
						const glm::vec2 at = corner + glm::vec2(static_cast<float>(fi) * fine, static_cast<float>(fj) * fine);
						const float notBuilt = NotBuiltAt(at + glm::vec2(fine * 0.5f));
						const auto a = project(at);
						const auto b = project(at + glm::vec2(fine, 0.0f));
						const auto c = project(at + glm::vec2(fine, fine));
						const auto d = project(at + glm::vec2(0.0f, fine));
						if (a && b && c && d && notBuilt < 1.0f)
						{
							list->AddQuadFilled(*a, *b, *c, *d,
							                    Rgba(230.0f, 30.0f, 30.0f, static_cast<uint32_t>((1.0f - notBuilt) * 200.0f)));
						}
					}
				}
				continue;
			}
			const auto a = project(corner);
			const auto b = project(corner + glm::vec2(span, 0.0f));
			const auto c = project(corner + glm::vec2(span, span));
			const auto d = project(corner + glm::vec2(0.0f, span));
			if (a && b && c && d)
			{
				list->AddQuadFilled(*a, *b, *c, *d, colour);
			}
		}
	}
	// the contour lines: along each edge between two squares in different contours
	if (contourStep > 0.0f)
	{
		const float span = habitat::k_TexelMetres * static_cast<float>(step);
		const auto squareAt = [&](int i, int j) -> const Square& {
			return squares[(static_cast<size_t>(i) * static_cast<size_t>(across)) + static_cast<size_t>(j)];
		};
		const auto line = [&](glm::vec2 from, glm::vec2 to) {
			const auto a = project(from);
			const auto b = project(to);
			if (a && b)
			{
				list->AddLine(*a, *b, IM_COL32(0, 0, 0, 220), 1.5f);
			}
		};
		for (int i = 0; i < across; ++i)
		{
			for (int j = 0; j < across; ++j)
			{
				const auto& here = squareAt(i, j);
				if (!here.drawn)
				{
					continue;
				}
				const glm::vec2 corner(static_cast<float>(centre.x - reach + (i * step)) * habitat::k_TexelMetres,
				                       static_cast<float>(centre.y - reach + (j * step)) * habitat::k_TexelMetres);
				if (i + 1 < across && squareAt(i + 1, j).drawn &&
				    ContourOf(here.value, contourStep) != ContourOf(squareAt(i + 1, j).value, contourStep))
				{
					line(corner + glm::vec2(span, 0.0f), corner + glm::vec2(span, span));
				}
				if (j + 1 < across && squareAt(i, j + 1).drawn &&
				    ContourOf(here.value, contourStep) != ContourOf(squareAt(i, j + 1).value, contourStep))
				{
					line(corner + glm::vec2(0.0f, span), corner + glm::vec2(span, span));
				}
			}
		}
	}
	// the drawn waterlines (fresh white, the sea's yellow) and the streams' points (blue) over the view
	const glm::vec2 least = glm::vec2(centre - reach) * habitat::k_TexelMetres;
	const glm::vec2 most = glm::vec2(centre + reach + 1) * habitat::k_TexelMetres;
	const auto inView = [&](glm::vec2 p) { return p.x >= least.x && p.y >= least.y && p.x <= most.x && p.y <= most.y; };
	const auto drawPieces = [&](const std::vector<glm::vec2>& ends, uint32_t colour) {
		for (size_t i = 0; i + 1 < ends.size(); i += 2)
		{
			if (!inView(ends[i]) && !inView(ends[i + 1]))
			{
				continue;
			}
			const auto a = project(ends[i]);
			const auto b = project(ends[i + 1]);
			if (a && b)
			{
				list->AddLine(*a, *b, colour, 2.5f);
			}
		}
	};
	if (maps.shore != nullptr)
	{
		drawPieces(maps.shore->ends, IM_COL32(255, 255, 255, 255));
	}
	drawPieces(_habitat->SeaShore().ends, IM_COL32(255, 220, 0, 255));
	if (Locator::entitiesRegistry::has_value())
	{
		Locator::entitiesRegistry::value().Each<const ecs::components::Stream>([&](const ecs::components::Stream& stream) {
			for (size_t i = 0; i + 1 < stream.points.size(); ++i)
			{
				const glm::vec2 from(stream.points[i].x, stream.points[i].z);
				const glm::vec2 to(stream.points[i + 1].x, stream.points[i + 1].z);
				if (!inView(from) && !inView(to))
				{
					continue;
				}
				const auto a = project(from);
				const auto b = project(to);
				if (a && b)
				{
					list->AddLine(*a, *b, IM_COL32(30, 90, 255, 255), 3.0f);
					list->AddCircleFilled(*a, 4.0f, IM_COL32(30, 90, 255, 255));
				}
			}
		});
	}
	// the legend
	ImGui::SetNextWindowBgAlpha(0.8f);
	if (ImGui::Begin("Habitat", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoFocusOnAppearing))
	{
		const auto at = habitat::TexelAt(map, centre.x, centre.y);
		ImGui::Text("View: %s (%d m a square)", std::string(k_ShowNames.at(static_cast<size_t>(show))).c_str(),
		            static_cast<int>(habitat::k_TexelMetres) * step);
		ImGui::Text("Focus: fresh %.2f m, sea %.2f m, fertility %.2f, slope %.1f deg, built %.2f m, sand %.2f",
		            static_cast<double>(at.fresh), static_cast<double>(at.sea), static_cast<double>(at.fertility),
		            static_cast<double>(at.slope), static_cast<double>(at.built), static_cast<double>(at.sand));
		ImGui::Text("Map %d x %d texels of %.0f m; water %.0f ms; %zu tiles made, %.1f ms", map.side, map.side,
		            static_cast<double>(habitat::k_TexelMetres), _habitat->WaterMs(), _habitat->TilesMade(),
		            _habitat->TilesMs());
		if (show == Show::Outcome)
		{
			ImGui::TextUnformatted("catch-all green, liked rows blue, orange, purple (by share), white: nothing grows");
			ImGui::Text("Land squares %zu, mostly liked rows %zu; bare by slope %zu, by sand %zu, by buildings and fields %zu, "
			            "by the painted habitat %zu",
			            landSquares, reedsSquares, bareBySlope, bareBySand, bareByBuildings, bareByPaint);
		}
		if (show == Show::Coast && band > 0)
		{
			ImGui::Text("Reeds' band (within %.0f m of fresh water): %zu texels, %.0f%% thinned by the coast fade",
			            static_cast<double>(k_ReedsBand), band,
			            100.0 * static_cast<double>(bandThinned) / static_cast<double>(band));
		}
		if (contourStep > 0.0f)
		{
			ImGui::Text("Contours every %g", static_cast<double>(contourStep));
		}
		ImGui::TextUnformatted("Lines: fresh shore white, sea shore yellow, streams blue");
	}
	ImGui::End();
}
