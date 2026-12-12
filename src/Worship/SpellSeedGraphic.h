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

#include <optional>

#include <entt/entity/entity.hpp>
#include <glm/mat3x3.hpp>
#include <glm/mat4x4.hpp>
#include <glm/vec3.hpp>

#include "Enums.h"
#include "Visual/RenderModes.h"

// SpellSeedGraphic: the seed's mesh floating over a spell icon or inside a one-shot orb, its holder effect
// (GSpellSeedInfo.holderParticle) and its power-up band.

namespace openblack::worship::seed_graphic
{
/// The mesh (GSpellSeedInfo.mesh) at pos.y + meshHeight x scale (-1.5), the holder effect at pos.y +
/// holderHeight x scale, and the band when pu != -1. worldPosition: the point it floats at.
entt::entity Create(const glm::vec3& worldPosition, SpellSeedType seed, PlayerNames player, float scale, int powerUp);

/// The matrix the glints on a new graphic read (SpellSeedGraphic::glintModel): its mesh's matrix as it is made, with no
/// angle and the graphic's scale on the diagonal, without the seed info's scale. A scale of 1 gives the identity at the
/// mesh position; any other is put on the zeroed matrix's diagonal, the position added to its zeroed translation
[[nodiscard]] glm::mat4 CreationGlintModel(const glm::vec3& meshPosition, float scale);
/// The matrix the glints read after DrawSpellGraphic has drawn the mesh: at the mesh position, turned by the spin, at
/// size (the seed info's scale x the graphic's), as an object is placed. The holder effect steps before the draw, so its
/// glints read the draw before
[[nodiscard]] glm::mat4 DrawnGlintModel(const glm::vec3& meshPosition, float spin, float size);

/// The mesh's resource id a graphic of the seed shows for its player: the seed's mesh, the flying flock's bat or dove
/// by the player's alignment
[[nodiscard]] uint32_t MeshIdOf(SpellSeedType seed, PlayerNames player);

/// The material properties a seed's mesh takes whenever a graphic or a seed object of its type is made: the beam
/// explosion's is drawn additive, without writing Z and single-sided; every other seed keeps its mesh's materials
[[nodiscard]] std::optional<graphics::render_modes::MaterialProperties> SeedMaterial(SpellSeedType seed);
/// Whether a seed's mesh is drawn with the first environment map, as a graphic or seed object of its type is made:
/// the food's (3) and the creature spells' phials' (12 to 27)
[[nodiscard]] bool TakesEnvironmentMap(SpellSeedType seed);
/// A creature spell phial's pulse after a draw: its phase, kept from 0 to 1, and the pulse it gives, 0 to 1
struct PhialPulse
{
	float phase;
	float pulse;
};
/// A phial's pulse moved on by a draw of `seconds`: the phase by 0.35 a second for the freeze phial, else 0.5, brought
/// back into 0 to 1; the pulse (sin(phase x two pi) + 1) / 2, each step rounded to a float as the original's
[[nodiscard]] PhialPulse StepPhialPulse(float phase, bool freeze, float seconds);
/// A new graphic or seed object of the seed, with its mesh: the seed's material properties on that mesh (shared by every
/// object drawing it), and the object then drawn sorted (components::NeedsSorting)
void TakeSeedMaterial(entt::entity object, SpellSeedType seed);

/// Removes the graphic with its 3D objects and effect
void Delete(entt::entity graphic);
/// Whether the graphic is drawn this frame: its mesh, its bands and its holder effect go out of the draw together, as
/// the owner whose draw draws them is not drawn, and come back with it
void SetDrawn(entt::entity graphic, bool drawn);

/// The power-up level (the band object appears for a level and stays when the level goes back to -1;
/// DrawSpellGraphic draws it pu + 1 times, none at -1)
void SetPowerUpType(entt::entity graphic, int powerUp);
/// Auto-updated graphics step their holder effect every turn (ProcessTurn)
void SetAutoUpdate(entt::entity graphic, bool autoUpdate);
/// The graphic becomes the player's, and so does its holder effect (the mesh follows at the next refresh)
void SetPlayer(entt::entity graphic, PlayerNames player);
/// The power-up band's size factor (0.5 on a worship icon)
void SetBandScale(entt::entity graphic, float bandScale);

/// Called by a one-shot orb every drawn frame (point: the orb's drawn matrix applied to its mesh box centre, scale =
/// orb scale x 0.6): the mesh at point + meshHeight x scale, the effect at + holderHeight x scale, and the holder
/// effect moved there, magnitude = scale, stepped by milliseconds
void DrawUpdateAtPos(entt::entity graphic, const glm::vec3& point, float scale, float milliseconds);
/// The holder effect stepped by milliseconds
void UpdateOnly(entt::entity graphic, float milliseconds);
/// Player seeds: the mesh turning about y at 2 rad/s, at GSpellSeedInfo.scale x scale, drawn with the owner's alpha
/// (0xFF opaque; the orb gives 0x95); the bands
void DrawSpellGraphic(entt::entity graphic, uint8_t alpha, float milliseconds);
/// For every built worship-site and town-centre icon the object draw list drew on the screen this frame (every one with
/// the debug switch, ecs::draw_steps): UpdateOnly + DrawSpellGraphic with alpha 0xFF
void UpdateIconGraphics(float milliseconds);

/// Every turn, with the spells: the auto-updated graphics step their holder effect; every 30 turns the FLYING_FLOCK
/// mesh is redone for the player's alignment
void ProcessTurn();

/// How many band levels a graphic shows at a power-up: pu + 1, none at -1 (each level is drawn twice)
[[nodiscard]] int BandLevels(int powerUp);
/// A band's alpha in a graphic drawn at `alpha`: (60 x alpha) >> 8, so 34 in a one-shot orb (149) and 59 on an icon
[[nodiscard]] uint8_t BandAlpha(uint8_t alpha);
/// The alpha a town centre's icon draws its seed graphic with: the blue byte of the icon's colour once the land's light
/// there (`landDiffuse`, a D3DCOLOR) is combined with the white tint, (blue x 255) >> 8. A worship site's icon draws
/// with 0xFF
[[nodiscard]] uint8_t TownCentreIconAlpha(uint32_t landDiffuse);
/// The band's matrix as rows (world = sum local_i row_i): identity, rows 1 and 2 swapped with the old row 1 negated,
/// then turned in (x, z) by base + the band angle, in (x, y) by 0.3, in (x, z) by k and in (x, y) by 0.2; base, k = 0,
/// -1 for the first band level, 0.5, 1 for the others
[[nodiscard]] glm::mat3 BandRotation(float bandAngle, size_t index);

/// The particle systems' global phase (+ ms x 0.001 / 3.33, 0..1), per frame
void UpdatePhase(float milliseconds);
[[nodiscard]] float Phase();
} // namespace openblack::worship::seed_graphic
