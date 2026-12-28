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

#include <array>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <glm/vec2.hpp>

/// A land's painted habitat (`<land>.habitat` beside its .lnd, written by BW Land Studio; docs/wiki/sdk/grass.md#placement
/// and coordination/habitat_channels_spec.md): planes of one byte a vertex of the land, 0 unpainted, 1 to 255 a painted
/// value in each channel's unit. Pure: the file's bytes in, its planes and their painted values at a point out
namespace openblack::mod_habitat
{

/// The vertices a side (the land's 512 cells plus one), each 10 m apart
inline constexpr int k_HabitatSide = 513;
inline constexpr float k_HabitatVertexMetres = 10.0f;
/// The painted border melts into the computed value over this many metres inside it
inline constexpr float k_HabitatFeatherMetres = 15.0f;

/// One channel: its four-letter id and its plane (k_HabitatSide squared bytes, index x + z * k_HabitatSide, the file's own
/// order)
struct HabitatChannel
{
	std::array<char, 4> id {};
	std::vector<uint8_t> plane;
};
struct HabitatFile
{
	std::vector<HabitatChannel> channels;
	/// the channel of an id ("WETS", "SALT", "FERT", "TEMP", "NOVG"), none when the file has none
	[[nodiscard]] const HabitatChannel* Channel(std::string_view id) const;
};
/// The file read from its bytes: the signature "BWHB", version 1, 513 by 513, the channels' table, then one zlib stream of
/// every plane in the table's order; none (with the reason in `error`) for any other signature, version or size, or a
/// stream that does not hold every plane. Unknown ids are kept
[[nodiscard]] std::optional<HabitatFile> HabitatFileOf(std::span<const uint8_t> bytes, std::string& error);

/// A plane's feather: each painted vertex's weight, rising from the computed value to the painted one over
/// k_HabitatFeatherMetres inside the painted border by a smooth step of the distance to the nearest unpainted vertex
/// (searched within the feather's reach; 1 beyond it), 0 for an unpainted vertex
[[nodiscard]] std::vector<float> FeatherOf(std::span<const uint8_t> plane);

/// A plane's painted value at a world point (x and z, metres): the painted vertices of its cell blended bilinearly, the
/// unpainted ones left out of the value's weights; and the weight the painted value takes over the computed one there
/// (the corners' feathers blended by the same weights, an unpainted corner's 0). Weight 0 where nothing is painted
struct Painted
{
	float value {0.0f};
	float weight {0.0f};
};
[[nodiscard]] Painted PaintedAt(std::span<const uint8_t> plane, std::span<const float> feather, glm::vec2 point);

/// The painted values in the engine's units (the spec's): WETS and SALT the metres to fresh water and to the sea, (255 - v)
/// x 0.25; FERT, TEMP and NOVG a share, (v - 1) / 254
[[nodiscard]] float MetresOfPainted(float value);
[[nodiscard]] float ShareOfPainted(float value);

} // namespace openblack::mod_habitat
