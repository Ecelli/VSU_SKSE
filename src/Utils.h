#pragma once

#include <filesystem>
#include <vector>

namespace Utils
{
	inline constexpr std::string_view RULE_SUFFIX = "_VSU.ini"sv;

	// Returns the rule files found in the rule folder, sorted deterministically.
	// A missing folder is treated as an empty database.
	[[nodiscard]] std::vector<std::filesystem::path> FindRuleFiles();
}
