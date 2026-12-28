# ModHabitatTables.py: writes ModHabitatTables.h, the habitat map's two fixed tables, so the map is built from IEEE
# additions, multiplications, divisions, square roots and comparisons alone and gives the same bytes on every machine
# (a CPU's math library may round exp or acos an ulp apart; docs/wiki/sdk/habitat.md). Run from the repository's root:
#   python -I src/ModHabitatTables.py > src/ModHabitatTables.h && clang-format -i src/ModHabitatTables.h
# - k_FertilityKernel: the fertility blur's Gaussian, sigma = (12 m / 2.355) / 5 m texels, out to ceil(3 sigma) texels,
#   each weight exp(-i^2 / (2 sigma^2)) then all over their sum, every step in float32 as the C++ did it
# - k_SlopeCosines: cos((k + 0.5) x 0.5 degrees) for k = 0..254, each in float32: a normal's y at or under entry k has a
#   slope past (k + 0.5) half degrees, so the count of entries it is at or under is its slope's byte (round(degrees / 0.5))
import math
import struct


def f32(value):
    return struct.unpack("<f", struct.pack("<f", value))[0]


def literal(value):
    text = repr(f32(value))
    return (text if "e" in text or "." in text else text + ".0") + "f"


sigma = f32(f32(f32(12.0) / f32(2.355)) / f32(5.0))
radius = max(0, math.ceil(f32(3.0) * sigma))
weights = []
for i in range(-radius, radius + 1):
    weights.append(f32(math.exp(f32(f32(-0.5) * f32(i * i)) / f32(sigma * sigma))))
total = f32(0.0)
for w in weights:
    total = f32(total + w)
kernel = [f32(w / total) for w in weights]
cosines = [f32(math.cos(math.radians((k + 0.5) * 0.5))) for k in range(255)]

print("""/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

// Written by src/ModHabitatTables.py (python -I src/ModHabitatTables.py > src/ModHabitatTables.h, then clang-format -i): change that, not this

#pragma once

#include <array>

namespace openblack::mod_habitat
{

/// The fertility blur's weights, texel -4 to 4 (ModHabitatTables.py)""")
print("inline constexpr std::array<float, %d> k_FertilityKernel = {" % len(kernel))
print(",\n".join("    " + literal(w) for w in kernel) + "};")
print("""/// cos((k + 0.5) x 0.5 degrees): a normal's y at or under entry k has a slope past (k + 0.5) half degrees
/// (ModHabitatTables.py)""")
print("inline constexpr std::array<float, %d> k_SlopeCosines = {" % len(cosines))
print(",\n".join("    " + literal(c) for c in cosines) + "};")
print("""
} // namespace openblack::mod_habitat""")
