#pragma once
#include <ClibUtil/detail/SimpleIni.h>
#include <unordered_set>
#include "CLibUtilsQTR/Translator.hpp"

namespace Cooking {
    constexpr auto pluginFile = "ImmersiveCooking.esp";
    constexpr auto settingsPath = "Data/SKSE/Plugins/ImmersiveCooking.ini";
    constexpr auto batchHeadingKey = "$IC_BatchHeading";
    constexpr auto batchNameKey = "$IC_BatchName";
    constexpr auto stationFullKey = "$IC_StationFull";
    constexpr auto storageUnavailableKey = "$IC_StorageUnavailable";
    constexpr auto settingsLabelKey = "$IC_Settings";
    constexpr auto timeDaysKey = "$IC_TimeDays";
    constexpr auto timeHoursKey = "$IC_TimeHours";
    constexpr auto timeMinutesKey = "$IC_TimeMinutes";
    constexpr auto timeSecondsKey = "$IC_TimeSeconds";

    struct LoreboxSettings {
        std::wstring heading;
        std::wstring title = L"#E9954A";
        std::wstring cooking = L"#FFCC80";
        std::wstring cooling = L"#9AA0A6";
        std::wstring separator = L"#9AA0A6";
    };

    struct StationSettings {
        std::uint32_t limit{};
        std::vector<RE::BGSKeyword*> workbenchKeywords;
    };

    struct FeatureToggle {
        const char* key;
        const char* labelKey;
        bool defaultEnabled;
        std::atomic_bool enabled{defaultEnabled};
    };

    struct Config {
        RE::TESBoundObject* batch{};
        RE::TESBoundObject* timer{};
        RE::TESBoundObject* ready{};
        RE::TESBoundObject* cooling{};
        RE::TESObjectMISC* ingredients{};
        RE::BGSKeyword* loreKeyword{};
        FeatureToggle timedCooking{.key = "CookingTakesTime", .labelKey = "$IC_TimedCooking", .defaultEnabled = true};
        FeatureToggle npcCooking{.key = "NPCsMakeMeals", .labelKey = "$IC_NPCsMakeMeals", .defaultEnabled = true};
        FeatureToggle npcsKeepCollectedFood{.key = "NPCsKeepCollectedFood", .labelKey = "$IC_NPCsKeepCollectedFood", .defaultEnabled = false};
        FeatureToggle portableCooking{.key = "PortableCooking", .labelKey = "$IC_PortableCooking", .defaultEnabled = true};
        FeatureToggle portableCookingAnimations{.key = "PortableCookingAnimations", .labelKey = "$IC_PortableCookingAnimations", .defaultEnabled = true};
        static constexpr std::array featureToggles{
            &Config::timedCooking, &Config::npcCooking, &Config::npcsKeepCollectedFood, &Config::portableCooking,
            &Config::portableCookingAnimations
        };
        LoreboxSettings lorebox;
        clib_utilsQTR::Translator translations{clib_utilsQTR::Translator::Table{}};
        std::unordered_map<const RE::BGSConstructibleObject*, RE::BGSKeyword*> recipes;
        std::unordered_set<RE::BGSKeyword*> speedKeywords;
        std::unordered_map<RE::TESBoundObject*, StationSettings> stations;
        std::unordered_map<RE::BGSKeyword*, StationSettings> keywordStations;
        bool Load();
        static void SetFeature(FeatureToggle& toggle, bool enabled);
        const StationSettings* GetStationSettings(RE::TESBoundObject* station) const;
        void AddRecipeKeywordsToStation(RE::TESFurniture* furniture, const StationSettings& settings,
                                        bool sharedMenu = false);

    private:
        using WorkbenchKeywordsByName = std::unordered_map<std::string, RE::BGSKeyword*>;

        void LoadLoreboxColors(const CSimpleIniA& ini);
        void LoadTranslations();
        bool LoadRecipes(const CSimpleIniA& ini, WorkbenchKeywordsByName& workbenchKeywordsByName,
                         std::unordered_map<RE::BGSConstructibleObject*, RE::BGSKeyword*>& recipeWorkbenchKeywords);
        bool LoadStations(const CSimpleIniA& ini, const WorkbenchKeywordsByName& workbenchKeywordsByName);
        std::unordered_set<RE::TESFurniture*> furnitureWithRecipes;
        const std::vector<RE::BGSKeyword*>* last_portable_kws{};
    };

    inline Config config;
    constexpr auto presetsPath = "Data/SKSE/Plugins/ImmersiveCooking/presets";
    std::vector<const CSimpleIniA::TKeyVal::value_type*> GetEntries(const CSimpleIniA& ini, const char* section);
}