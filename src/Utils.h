#pragma once

#include <filesystem>
#include <vector>
#include <string_view>

namespace RE
{
	class TESForm;
}

namespace Rules
{
	// Rebuilds the rule database.
	void Load();

	// Returns the item's state (1..3), or 0 when the item is unknown.
	// State is per (modID, item, sex), since a rule may enable only one sex.
	int GetState(std::string_view modID, RE::TESForm* item, bool female);

	// Returns the item linked to newState, or nullptr when there is none.
	RE::TESForm* GetTarget(std::string_view modID, RE::TESForm* item, int newState, bool female);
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
