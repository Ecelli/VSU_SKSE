#pragma once
/*  
 Copyright (C) 2026  Ecelli

 This program is free software: you can redistribute it and/or modify
 it under the terms of the GNU General Public License as published by
 the Free Software Foundation, either version 3 of the License, or
 (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program.  If not, see <https://www.gnu.org/licenses/>.
*/
 
#include <cstdint>
#include <filesystem>
#include <string_view>
#include <vector>

namespace Rules
{
	// Rebuilds the rule database.
	void Load();

	// Returns the item's state (1..3), or 0 when the item is unknown for this sex.
	// State is per (modID, item, sex), since a rule may enable only one sex.
	int GetItemState(std::string_view modID, std::uint32_t item, bool female);

	// Returns the form linked to newState for this item, or 0 when there is none.
	std::uint32_t GetTargetItem(std::string_view modID, std::uint32_t item, int newState, bool female);
}

namespace Utils
{
	// TODO: relax matching to be case insensitive. The user guide requires _VSU.ini, but Windows
	// filesystems are case insensitive
	inline constexpr std::string_view kRuleSuffix = "_VSU.ini"sv;

	// Returns the rule files found in the rule folder, sorted deterministically.
	// A missing folder is treated as an empty database.
	[[nodiscard]] std::vector<std::filesystem::path> FindRuleFiles();
}
