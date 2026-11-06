#include "Config.h"

#include <charconv>

#include <ClibUtil/string.hpp>
#include "CLibUtilsQTR/PresetHelpers/PresetHelpersTXT.hpp"
namespace Cooking {
    Config config;
    namespace {
        constexpr auto configPath = "Data/SKSE/Plugins/CookingTakesTime.ini";
        constexpr auto potGroup = "CookingTakesTimePots";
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
        maxJobs = std::max(1u, GetPrivateProfileIntA("General", "MaxJobsPerPot", 2, configFile.c_str()));
        PresetHelpers::TXT_Helpers::GatherForms("Data/SKSE/Plugins/Containerize/formGroups");
        if (!PresetHelpers::formGroups.contains(potGroup) ||
            PresetHelpers::formGroups.at(potGroup).empty()) {
            logger::error("CookingTakesTimePots form group is missing or empty.");
            return false;
        }
        PresetHelpers::TXT_Helpers::GatherForms("Data/SKSE/Plugins/CookingTakesTime/formGroups");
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
    bool Config::Supports(RE::TESBoundObject* food) const { return std::ranges::contains(foods, food); }
    bool Config::SupportsStation(RE::TESObjectREFR* station) const {
        return PresetHelpers::formGroups.at(potGroup).contains(station->GetBaseObject()->GetFormID());
    }
}
