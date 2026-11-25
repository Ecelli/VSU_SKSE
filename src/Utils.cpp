#include "Utils.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <map>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace
{
	struct Rule
	{
		std::array<RE::TESForm*, 3> forms{};
		bool male{};
		bool female{};
	};

	struct ModData
	{
		// Authoring record, used to report conflicts and to rebuild the lookups below.
		std::vector<Rule> rules;
		// Per-sex lookups: {rule index, state}. State is per (modID, form, sex), because a rule
		// may enable only one sex, so the same form can have a different state for each sex.
		std::unordered_map<const RE::TESForm*, std::pair<std::size_t, int>> male;
		std::unordered_map<const RE::TESForm*, std::pair<std::size_t, int>> female;
	};

	std::map<std::string, ModData, std::less<>> g_mod_data;

	// Case-sensitive suffix check on the native path, avoiding a std::string conversion per entry.
	bool PathEndsWith(const std::filesystem::path& path, const std::filesystem::path& suffix)
	{
		const auto& name = path.native();
		const auto& tail = suffix.native();
		return name.size() >= tail.size() && name.compare(name.size() - tail.size(), tail.size(), tail) == 0;
	}
}

namespace Rules
{
	void Load()
	{
		g_mod_data.clear();
	}

	int GetState(std::string_view, const RE::TESForm*, bool)
	{
		return 0;
	}

	RE::TESForm* GetTarget(std::string_view, const RE::TESForm*, int, bool)
	{
		return nullptr;
	}
}

namespace Utils
{
	std::vector<std::filesystem::path> FindRuleFiles()
	{
		std::vector<std::filesystem::path> files;
		const std::filesystem::path folder = R"(.\Data\vsu)";
		const std::filesystem::path suffix{ kRuleSuffix };

		std::error_code ec;
		if (!std::filesystem::is_directory(folder, ec)) {
			logger::warn("VSU rule folder not found: {}", folder.string());
			return files;
		}

		std::filesystem::directory_iterator it{ folder, ec };
		if (ec) {
			logger::error("Failed to read VSU rule folder {}: {}", folder.string(), ec.message());
			return files;
		}

		for (const auto& file : it) {
			std::error_code fileEc;
			if (!file.is_regular_file(fileEc)) {
				continue;
			}

			if (PathEndsWith(file.path(), suffix)) {
				files.push_back(file.path());
			}
		}

		std::ranges::sort(files);

		if (files.empty()) {
			logger::warn("No *_VSU.ini files found in {}", folder.string());
		}

		return files;
	}
}
