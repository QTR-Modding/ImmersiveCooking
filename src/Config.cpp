#include "Config.h"

#include "CLibUtilsQTR/PresetHelpers/PresetHelpersTXT.hpp"
namespace Cooking {
    Config config;
    namespace {
        constexpr auto configPath = "Data/SKSE/Plugins/CookingTakesTime.ini";
    }
    bool Config::Load() {
        const auto data = RE::TESDataHandler::GetSingleton();
        constexpr RE::FormID batchID = 0x800;
        constexpr RE::FormID timerID = 0x801;
        constexpr RE::FormID readyID = 0x802;
        batch = data->LookupForm<RE::TESBoundObject>(batchID, pluginFile);
        timer = data->LookupForm<RE::TESBoundObject>(timerID, pluginFile);
        ready = data->LookupForm<RE::TESBoundObject>(readyID, pluginFile);
        const auto bench = FormReader::GetFormFromString("CraftingCookpot");
        cookingKeyword = bench ? bench->As<RE::BGSKeyword>() : nullptr;
        maxJobs = std::max(1u, GetPrivateProfileIntA("General", "MaxJobsPerPot", 2, configPath));
        PresetHelpers::TXT_Helpers::GatherForms("Data/SKSE/Plugins/CookingTakesTime/formGroups");
        char buffer[8192]{};
        GetPrivateProfileSectionA("CookingKeywords", buffer, sizeof(buffer), configPath);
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
            const auto keyword = RE::TESForm::LookupByEditorID<RE::BGSKeyword>(entry.substr(separator + 1));
            if (!keyword) {
                logger::error("Cooking keyword '{}' does not exist.", entry.substr(separator + 1));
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
        return batch && timer && ready && cookingKeyword && !foods.empty();
    }
    bool Config::Supports(RE::TESBoundObject* food) const { return std::ranges::contains(foods, food); }
}
