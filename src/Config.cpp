#include "Config.h"

#include <charconv>

#include <ClibUtil/string.hpp>
#include "CLibUtilsQTR/PresetHelpers/PresetHelpersTXT.hpp"
namespace Cooking {
    Config config;
    namespace {
        constexpr auto configPath = "Data/SKSE/Plugins/CookingTakesTime.ini";
        std::vector<const CSimpleIniA::TKeyVal::value_type*> GetEntries(const CSimpleIniA& ini, const char* section) {
            std::vector<const CSimpleIniA::TKeyVal::value_type*> entries;
            if (const auto values = ini.GetSection(section)) {
                entries.reserve(values->size());
                for (const auto& entry : *values) entries.push_back(&entry);
                std::ranges::sort(entries, {}, [](const auto entry) { return entry->first.nOrder; });
            }
            return entries;
        }
    }
    bool Config::Load() {
        const auto data = RE::TESDataHandler::GetSingleton();
        const auto configFile = std::filesystem::absolute(configPath).string();
        CSimpleIniA ini;
        ini.SetUnicode();
        ini.SetMultiKey();
        if (ini.LoadFile(configFile.c_str()) < 0) {
            logger::error("Could not read cooking configuration '{}'.", configPath);
            return false;
        }
        constexpr RE::FormID batchID = 0x800;
        constexpr RE::FormID timerID = 0x801;
        constexpr RE::FormID readyID = 0x802;
        batch = data->LookupForm<RE::TESObjectMISC>(batchID, pluginFile);
        timer = data->LookupForm<RE::TESObjectMISC>(timerID, pluginFile);
        ready = data->LookupForm<RE::TESObjectMISC>(readyID, pluginFile);
        loreKeyword = RE::BGSKeyword::CreateKeyword("LoreBox_CookingTakesTime");
        const auto bench = FormReader::GetFormFromString("CraftingCookpot");
        cookingKeyword = bench ? bench->As<RE::BGSKeyword>() : nullptr;
        const auto ovenBench = FormReader::GetFormFromString("BYOHCraftingOven");
        ovenKeyword = ovenBench ? ovenBench->As<RE::BGSKeyword>() : nullptr;
        PresetHelpers::TXT_Helpers::GatherForms("Data/SKSE/Plugins/Containerize/formGroups");
        PresetHelpers::TXT_Helpers::GatherForms("Data/SKSE/Plugins/CookingTakesTime/formGroups");
        if (!LoadStations(ini)) return false;
        std::unordered_set<RE::FormID> assigned;
        for (const auto entry : GetEntries(ini, "CookingTimes")) {
            const auto group = PresetHelpers::formGroups.find(entry->first.pItem);
            if (group == PresetHelpers::formGroups.end()) {
                logger::error("Cooking form group '{}' does not exist.", entry->first.pItem);
                return false;
            }
            const std::string_view amount(entry->second);
            float hours{};
            const auto parsed = std::from_chars(amount.data(), amount.data() + amount.size(), hours);
            if (parsed.ec != std::errc{} || parsed.ptr != amount.data() + amount.size() || !std::isfinite(hours) ||
                hours <= 0) {
                logger::error("Cooking time for '{}' must be a positive finite number.", entry->first.pItem);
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
        return batch && timer && ready && cookingKeyword && ovenKeyword && loreKeyword && !foods.empty();
    }
    bool Config::LoadStations(const CSimpleIniA& ini) {
        for (const auto entry : GetEntries(ini, "Stations")) {
            const std::string name(entry->first.pItem);
            const std::string_view amount(entry->second);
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
