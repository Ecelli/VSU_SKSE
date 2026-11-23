#include "Utils.h"

#include <algorithm>

namespace Utils
{
	std::vector<std::filesystem::path> FindRuleFiles()
	{
		std::vector<std::filesystem::path> files;
		const std::filesystem::path folder = R"(.\Data\vsu)";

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

			const auto name = file.path().filename().string();
			if (name.ends_with(RULE_SUFFIX)) {
				files.push_back(file.path());
			}
		}

		std::ranges::sort(files);

		for (const auto& file : files) {
			logger::info("  Rule file: {}", file.filename().string());
		}

		if (files.empty()) {
			logger::warn("No *_VSU.ini files found in {}", folder.string());
		}

		return files;
	}
}
