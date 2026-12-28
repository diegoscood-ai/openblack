/******************************************************************************
 * Copyright (c) 2018-2026 openblack developers
 *
 * For a complete list of all authors, please refer to contributors.md
 * Interested in contributing? Visit https://github.com/openblack/openblack
 *
 * openblack is licensed under the GNU General Public License version 3.
 *******************************************************************************/

#pragma once

#include <filesystem>
#include <span>
#include <string>

// lndtool textures: each land's materials as PNGs in a folder of its own, <out>/<Land>/<Kind>_<n>.png, and the folder's
// catalog.tsv of their keys and material indices (land_textures::Catalogs); a texture several lands share is in each
// folder. The lands are taken in their file names' order, so the names are the same every time. Writes only to
// `out`, the user's own folder: the exported textures are game data
namespace openblack::lnd::export_textures
{

/// Exports the lands' textures into `out`; false, with why in `error`, when a land cannot be read or a file written
[[nodiscard]] bool Export(std::span<const std::filesystem::path> lands, const std::filesystem::path& out, std::string& error,
                          std::string& summary);

} // namespace openblack::lnd::export_textures
