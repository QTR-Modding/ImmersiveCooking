#include "Config.h"

#include <charconv>
#include <fstream>

#include "AoTAPI.h"
#include "CLibUtilsQTR/PresetHelpers/PresetHelpersTXT.hpp"
namespace Cooking {
    Config config;
    namespace {
        constexpr auto configPath = "Data/SKSE/Plugins/CookingTakesTime.ini";
    }
    bool Config::GeneratePreset() {
        char buffer[8192]{};
        GetPrivateProfileSectionA("CookingTimes", buffer, sizeof(buffer), configPath);
        for (auto line = buffer; *line; line += std::strlen(line) + 1) {
            const std::string_view entry(line);
            const auto separator = entry.find('=');
            if (separator == entry.npos) continue;
            const auto amount = entry.substr(separator + 1);
            float hours{};
            const auto parsed = std::from_chars(amount.data(), amount.data() + amount.size(), hours);
            if (parsed.ec != std::errc{} || parsed.ptr != amount.data() + amount.size() || !std::isfinite(hours) ||
                hours <= 0) {
                logger::error("Cooking time for '{}' must be a positive finite number.", entry.substr(0, separator));
                return false;
            }
            times.push_back({std::string(entry.substr(0, separator)), hours});
        }
        if (times.empty()) {
            logger::error("No cooking-time groups were configured.");
            return false;
        }
        const std::filesystem::path folder("Data/SKSE/Plugins/AlchemyOfTime/MISC/custom");
        std::error_code error;
        std::filesystem::create_directories(folder, error);
        if (error) {
            logger::error("Could not create cooking preset folder: {}", error.message());
            return false;
        }
        std::ofstream preset(folder / "CookingTakesTime.generated.yml", std::ios::trunc);
        preset << "ownerLists:\n- owners: 0x801~CookingTakesTime.esp\n  stages:\n  - no: 0\n    name: \"\"\n    "
                  "duration: .inf\n  finalFormEditorID: 0x802~CookingTakesTime.esp\n  transformers:\n";
        std::unordered_set<float> written;
        for (const auto& time : times) {
            if (!written.insert(time.hours).second) continue;
            preset << std::format("  - FormEditorID: {}\n    finalFormEditorID: 0x802~CookingTakesTime.esp\n",
                                  time.hours);
        }
        preset.close();
        presetPrepared = !preset.fail();
        return presetPrepared;
    }
    bool Config::Load() {
        if (!presetPrepared) return false;
        const auto data = RE::TESDataHandler::GetSingleton();
        constexpr RE::FormID batchID = 0x800;
        constexpr RE::FormID timerID = 0x801;
        constexpr RE::FormID readyID = 0x802;
        constexpr RE::FormID heatID = 0x803;
        batch = data->LookupForm<RE::TESBoundObject>(batchID, pluginFile);
        timer = data->LookupForm<RE::TESBoundObject>(timerID, pluginFile);
        ready = data->LookupForm<RE::TESBoundObject>(readyID, pluginFile);
        heat = data->LookupForm<RE::TESBoundObject>(heatID, pluginFile);
        loreKeyword = RE::BGSKeyword::CreateKeyword("LoreBox_CookingTakesTime");
        const auto bench = FormReader::GetFormFromString("CraftingCookpot");
        cookingKeyword = bench ? bench->As<RE::BGSKeyword>() : nullptr;
        maxJobs = std::max(1u, GetPrivateProfileIntA("General", "MaxJobsPerPot", 2, configPath));
        const auto timeAPI = AoTAPI::RequestAPI();
        if (!timeAPI) {
            logger::error("Alchemy of Time's value-keyword API is required.");
            return false;
        }
        PresetHelpers::TXT_Helpers::GatherForms("Data/SKSE/Plugins/CookingTakesTime/formGroups");
        std::unordered_set<RE::FormID> assigned;
        for (const auto& time : times) {
            const auto group = PresetHelpers::formGroups.find(time.group);
            if (group == PresetHelpers::formGroups.end()) {
                logger::error("Cooking form group '{}' does not exist.", time.group);
                return false;
            }
            const auto keyword = RE::TESForm::LookupByID<RE::BGSKeyword>(timeAPI->GetValueKeyword(time.hours));
            if (!keyword) return false;
            for (const auto id : group->second) {
                const auto food = FormReader::GetFormByID<RE::TESBoundObject>(id);
                const auto keywords = food ? food->As<RE::BGSKeywordForm>() : nullptr;
                if (!keywords || !assigned.insert(id).second) continue;
                keywords->AddKeyword(keyword);
                foods.push_back(food);
            }
        }
        return batch && timer && ready && heat && loreKeyword && cookingKeyword && !foods.empty();
    }
    bool Config::Supports(RE::TESBoundObject* food) const { return std::ranges::contains(foods, food); }
}
