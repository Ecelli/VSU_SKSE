#pragma once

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
