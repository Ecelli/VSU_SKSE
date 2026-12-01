#include "Utils.h"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

namespace
{
	struct Rule
	{
        std::string modID;
        std::array<std::optional<RE::FormID>, 3> forms{};
		bool male{};
		bool female{};
	};

	struct Entry
	{
		std::size_t rule{};
		int state{};
	};

    using FormMap = std::unordered_map<std::uint32_t, Entry>;

	struct ModData
	{
		// Authoring record: feeds the per-sex lookups below and carries rule data for conflicts.
		std::vector<Rule> rules;
		// Per-sex lookups keyed by form, because a rule may enable only one sex.
		FormMap male;
		FormMap female;
	};

	using Database = std::map<std::string, ModData, std::less<>>;

	Database g_modData;

    [[nodiscard]] std::string_view Trim(std::string_view text)
    {
        static constexpr std::string_view Whitespace = " \t\r\n\f\v";
        auto first = text.find_first_not_of(Whitespace);
        if (first == std::string_view::npos) return {};
        auto last = text.find_last_not_of(Whitespace);
        return text.substr(first, last - first + 1);
    } 

	// Converts HEX to INT (sugin uint32_t) from an "0x" prefixed hexadecimal form ID.
	[[nodiscard]] std::optional<std::uint32_t> FormID_toInt(std::string_view text)
	{
		if (text.size() < 3 || text[0] != '0' || (text[1] != 'x' && text[1] != 'X')) {
			return std::nullopt;
		}

		text.remove_prefix(2);
		std::uint32_t value{};
		const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value, 16);
		if (ec != std::errc{} || end != text.data() + text.size()) {
			return std::nullopt;
		}
		return value;
	}

    // Splits a rule line into exactly six trimmed fields. Return True if successful
	[[nodiscard]] bool SplitFields(std::string_view line, std::array<std::string_view, 6>& fields)
	{
		std::size_t count = 0;
		while (true) {
			const auto sep = line.find('|');
			if (count == fields.size()) {
				return false;
			}
			fields[count++] = Trim(line.substr(0, sep));
			if (sep == std::string_view::npos) {
				break;
			}
			line.remove_prefix(sep + 1);
		}
		return count == fields.size();
	}

	// Case-insensitive equality, since Papyrus string comparisons ignored case.
	[[nodiscard]] bool IEquals(std::string_view a, std::string_view b)
	{
		const util::iless less;
		return !less(a, b) && !less(b, a);
	}

    [[nodiscard]] std::optional<RE::FormID> ResolveItem(std::string_view text, RE::TESDataHandler& handler)
    {
        const auto trimmed = std::string(Trim(text));
        if (trimmed.empty() || IEquals(trimmed, "NONE")) {
            return std::nullopt;
        }
        
        if (const auto parts = REX::STR::SPLIT(trimmed, "~"); parts.size() == 2) {
            const auto localID = REX::STR::TO_NUM<std::uint32_t>(parts[0], true);
            if (auto* form = handler.LookupForm(localID, Trim(parts[1]))) {
                logger::info("ResolveItem: found form {:#x} via localID+editorID, mod {}", form->formID, Trim(parts[1]));
                return form->formID;
            }
            logger::info("ResolveItem: LookupForm FAILED for localID={:#x} editorID='{}'", localID, Trim(parts[1]));
            return std::nullopt;
        }
        
        if (REX::STR::IS_ONLY_HEX(trimmed, true)) {
            const auto id = REX::STR::TO_NUM<std::uint32_t>(trimmed, true);
            logger::info("ResolveItem: hex path, parsed FormID={:#x}", id);
            return id;
        }
        
        // Is editor ID
        if (auto* form = RE::TESForm::LookupByEditorID(std::string(trimmed))) {
            logger::info("ResolveItem: found form {:#x} via editorID '{}'", form->formID, trimmed);
            return form->formID;
        }
        
        logger::info("ResolveItem: FAILED to resolve '{}'", trimmed);
        return std::nullopt;
    }    
       

	// Rewrites CRLF and lone CR to LF so line numbers stay physical.
	void NormalizeNewlines(std::string& text)
	{
		std::size_t out = 0;
		for (std::size_t i = 0; i < text.size(); ++i) {
			if (text[i] != '\r') {
				text[out++] = text[i];
				continue;
			}
			text[out++] = '\n';
			if (i + 1 < text.size() && text[i + 1] == '\n') {
				++i;
			}
		}
		text.resize(out);
	}

	// Case-sensitive suffix check on the native path, avoiding a std::string conversion per entry.
	bool PathEndsWith(const std::filesystem::path& path, const std::filesystem::path& suffix)
	{
		const auto& name = path.native();
		const auto& tail = suffix.native();
		return name.size() >= tail.size() && name.compare(name.size() - tail.size(), tail.size(), tail) == 0;
	}

    std::optional<std::string> ReadFile(const std::filesystem::path& file)
    {
        std::ifstream input{ file, std::ios::binary };
        if (!input) {
            logger::error("Cannot read VSU rule file {}", file.filename().string());
            return std::nullopt;
        }
        std::string data{ std::istreambuf_iterator<char>{ input }, std::istreambuf_iterator<char>{} };
        if (data.starts_with("\xEF\xBB\xBF")) {
            data.erase(0, 3);
        }
        NormalizeNewlines(data);
        return data;
    }

    std::optional<Rule> ProcessLine(std::string_view line, RE::TESDataHandler& handler)
    {

		const auto fields = REX::STR::SPLIT(std::string(line), "|");
        if (fields.size() != 6 ) {
            logger::warn("expected 6 '|' separated fields");
			return std::nullopt;
        }
        
        const std::string_view modID = Trim(fields[0]);
        if (modID.empty()) {
            logger::warn("empty mod ID");
			return std::nullopt;
        }
        
        const bool male = Trim(fields[4]) == "1";
        const bool female = Trim(fields[5]) == "1";
        if (!male && !female) {
            logger::warn("rule enables neither male nor female, skipped");
			return std::nullopt;
        }
        
        Rule rule;
        rule.modID = modID;
        rule.forms = { ResolveItem(fields[1], handler),
                       ResolveItem(fields[2], handler),
                       ResolveItem(fields[3], handler) };
        rule.male = male;
        rule.female = female;
        if (!rule.forms[0] && !rule.forms[1] && !rule.forms[2]) {
            logger::warn("{}|{}|{}: NO forms found", fields[1], fields[2], fields[3]);
			return std::nullopt;
        }
        return rule;
        
    }

    bool StoreRule(const Rule& rule, Database& db)
    {
        bool retval = true;
        auto mod = db.find(rule.modID);
        if (mod == db.end()) {
            mod = db.try_emplace(rule.modID).first;
        }
        
        const auto ruleIndex = mod->second.rules.size();
        mod->second.rules.push_back(rule);
        
        auto insert = [&](FormMap& map, std::uint32_t form, const Entry& entry) {
            const auto [it, inserted] = map.try_emplace(form, entry);
            if (!inserted) {
                logger::warn("duplicate form in mod '{}' (state {} -> {}), keeping the last rule",
                             rule.modID, it->second.state, entry.state);
                retval = false;
            }
            it->second = entry;
        };
        
        for (std::size_t i = 0; i < rule.forms.size(); ++i) {
            if (!rule.forms[i]) continue;
            const Entry entry{ ruleIndex, static_cast<int>(i) + 1 };
            if (rule.male)   insert(mod->second.male, *rule.forms[i], entry);
            if (rule.female) insert(mod->second.female, *rule.forms[i], entry);
        }
        return retval;
    } 

	void LoadFile(const std::filesystem::path& file, Database& db)
	{
        auto data = ReadFile(file);
        if (!data) return;

		auto* handler = RE::TESDataHandler::GetSingleton();
		if (!handler) {
			logger::error("Cannot resolve VSU rules: data handler is not available");
			return;
		}

		const auto fileName = file.filename().string();
		int lineNo = 0;

        std::istringstream stream{ *data };
		std::string lineBuffer;
		while (std::getline(stream, lineBuffer)) {
			++lineNo;
			const auto line = Trim(lineBuffer);
			if (line.empty() || line.front() == '#') {
				continue;
			}

            auto ruleOpt = ProcessLine(line, *handler);
            if (!ruleOpt) {
                logger::warn("{}:{}: Unable to form proper Rule", fileName, lineNo);
                continue;
            }
            const Rule& rule = *ruleOpt;
            if (! StoreRule(rule, db)) {
                logger::warn("{}:{}: Rule has duplicate fields or conflicts with other rules", fileName, lineNo);
            }
		}
	}
}

namespace Rules
{
	void Load()
	{
		logger::info("Rebuilding VSU rule database..."sv);
		g_modData.clear();

		const auto files = Utils::FindRuleFiles();
		for (const auto& file : files) {
			logger::info("  Rule file: {}", file.filename().string());
			LoadFile(file, g_modData);
		}
		logger::info("Found {} VSU rule file(s)."sv, files.size());

	}

    FormMap GetModIDFormMap(std::string_view modID, bool female)
    {
		const auto modData = g_modData.find(modID);
		if (modData == g_modData.end()) {
			return FormMap();
		}
		return female ? modData->second.female : modData->second.male;
    }

	int GetItemState(std::string_view modID, std::uint32_t item, bool female)
	{

		const auto& map = GetModIDFormMap(modID, female);
		const auto entry = map.find(item);
		return entry == map.end() ? 0 : entry->second.state;
	}

	std::uint32_t GetTargetItem(std::string_view modID, std::uint32_t item, int newState, bool female)
	{
		if (newState < 1 || newState > 3) {
			return 0;
		}
		const auto modData = g_modData.find(modID);
		const auto& map = GetModIDFormMap(modID, female);
        const auto entry = map.find(item);
		if (entry == map.end()) {
			return 0;
		}

		// Targets come from the same rule that owns the item, so independent item groups per
		// modID never cross over.
		return modData->second.rules[entry->second.rule].forms[newState - 1].value_or(0);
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
