#include "VSU.h"

#include "Utils.h"

namespace VSU
{
	void Load()
	{
		logger::info("Loading VSU rule files..."sv);
		const auto files = Utils::FindRuleFiles();
		logger::info("Found {} VSU rule file(s)."sv, files.size());
	}
}
