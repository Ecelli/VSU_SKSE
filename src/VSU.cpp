#include "VSU.h"

#include "Utils.h"

namespace VSU
{
	void Load()
	{
		logger::info("Loading VSU rule files..."sv);
		const auto files = Utils::FindRuleFiles();
		for (const auto& file : files) {
			logger::info("  Rule file: {}", file.filename().string());
		}
            // file is a std::filesystem::path (or whatever element type)
            // file.filename(), file.stem(), file.extension(), etc.
		logger::info("Found {} VSU rule file(s)."sv, files.size());
	}
}
