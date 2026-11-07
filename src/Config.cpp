#include "Config.h"

#include <charconv>

#include <ClibUtil/string.hpp>
#include "CLibUtilsQTR/PresetHelpers/PresetHelpersTXT.hpp"
namespace Cooking {
    Config config;
    namespace {
        constexpr auto configPath = "Data/SKSE/Plugins/CookingTakesTime.ini";
    }
    bool Config::Load() {
        const auto data = RE::TESDataHandler::GetSingleton();
        const auto configFile = std::filesystem::absolute(configPath).string();
        constexpr RE::FormID batchID = 0x800;
        constexpr RE::FormID timerID = 0x801;
        constexpr RE::FormID readyID = 0x802;
        batch = data->LookupForm<RE::TESObjectMISC>(batchID, pluginFile);
        timer = data->LookupForm<RE::TESObjectMISC>(timerID, pluginFile);
        ready = data->LookupForm<RE::TESObjectMISC>(readyID, pluginFile);
        loreKeyword = RE::BGSKeyword::CreateKeyword("LoreBox_CookingTakesTime");
        const auto bench = FormReader::GetFormFromString("CraftingCookpot");
        cookingKeyword = bench ? bench->As<RE::BGSKeyword>() : nullptr;
        PresetHelpers::TXT_Helpers::GatherForms("Data/SKSE/Plugins/Containerize/formGroups");
        PresetHelpers::TXT_Helpers::GatherForms("Data/SKSE/Plugins/CookingTakesTime/formGroups");
        if (!LoadStations()) return false;
        char buffer[8192]{};
        GetPrivateProfileSectionA("CookingTimes", buffer, sizeof(buffer), configFile.c_str());
        std::unordered_set<RE::FormID> assigned;
        for (auto line = buffer; *line; line += std::strlen(line) + 1) {
            const std::string_view entry(line);
            const auto separator = entry.find('=');
            if (separator == entry.npos) continue;
            const auto group = PresetHelpers::formGroups.find(std::string(entry.substr(0, separator)));
            if (group == PresetHelpers::formGroups.end()) {
                logger::error("Cooking form group '{}' does not exist.", entry.substr(0, separator));
                return false;
            }
            const auto amount = entry.substr(separator + 1);
            float hours{};
            const auto parsed = std::from_chars(amount.data(), amount.data() + amount.size(), hours);
            if (parsed.ec != std::errc{} || parsed.ptr != amount.data() + amount.size() || !std::isfinite(hours) ||
                hours <= 0) {
                logger::error("Cooking time for '{}' must be a positive finite number.", entry.substr(0, separator));
                return false;
            }
            auto editorID = std::format("AoT_NKW_{}", hours);
            std::ranges::replace(editorID, '.', '_');
            clib_util::string::replace_all(editorID, "-", "minus_");
            clib_util::string::replace_all(editorID, "+", "plus_");
            const auto keyword = RE::TESForm::LookupByEditorID<RE::BGSKeyword>(editorID);
            if (!keyword) {
                logger::error("Cooking keyword '{}' does not exist.", editorID);
                return false;
            }
            for (const auto id : group->second) {
                const auto food = FormReader::GetFormByID<RE::TESBoundObject>(id);
                const auto keywords = food ? food->As<RE::BGSKeywordForm>() : nullptr;
                if (!keywords || !assigned.insert(id).second) continue;
                keywords->AddKeyword(keyword);
                foods.push_back(food);
            }
        }
        return batch && timer && ready && cookingKeyword && loreKeyword && !foods.empty();
    }
    bool Config::LoadStations() {
        const auto path = std::filesystem::absolute(configPath).string();
        char buffer[8192]{};
        const auto size = GetPrivateProfileSectionA("Stations", buffer, sizeof(buffer), path.c_str());
        if (size == sizeof(buffer) - 2) {
            logger::error("Station configuration is too large.");
            return false;
        }
        for (auto line = buffer; *line; line += std::strlen(line) + 1) {
            const std::string_view entry(line);
            const auto separator = entry.find('=');
            if (separator == entry.npos) continue;
            const auto name = std::string(entry.substr(0, separator));
            const auto amount = entry.substr(separator + 1);
            std::uint32_t limit{};
            const auto parsed = std::from_chars(amount.data(), amount.data() + amount.size(), limit);
            if (parsed.ec != std::errc{} || parsed.ptr != amount.data() + amount.size() || limit == 0) {
                logger::error("Station limit for '{}' must be a positive integer.", name);
                return false;
            }
            const auto assign = [&](RE::TESForm* form) {
                if (form) {
                    if (const auto furniture = form->As<RE::TESFurniture>()) {
                        stationLimits[furniture] = limit;
                        return true;
                    }
                    if (const auto keyword = form->As<RE::BGSKeyword>()) {
                        keywordLimits[keyword] = limit;
                        return true;
                    }
                }
                logger::error("Station '{}' must resolve to furniture or a keyword.", name);
                return false;
            };
            if (const auto group = PresetHelpers::formGroups.find(name); group != PresetHelpers::formGroups.end()) {
                for (const auto id : group->second)
                    if (!assign(FormReader::GetFormByID(id))) return false;
            } else if (!assign(FormReader::GetFormFromString(name)))
                return false;
        }
        if (stationLimits.empty() && keywordLimits.empty()) {
            logger::error("Station configuration is missing or empty.");
            return false;
        }
        return true;
    }
    bool Config::Supports(RE::TESBoundObject* food) const { return std::ranges::contains(foods, food); }
    std::uint32_t Config::GetStationLimit(RE::TESFurniture* furniture) const {
        if (const auto found = stationLimits.find(furniture); found != stationLimits.end()) return found->second;
        for (const auto keyword : furniture->GetKeywords())
            if (const auto found = keywordLimits.find(keyword); found != keywordLimits.end()) return found->second;
        return 0;
    }
}
