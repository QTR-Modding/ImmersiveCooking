#pragma once
#include <ClibUtil/detail/SimpleIni.h>

namespace Cooking {
    constexpr auto pluginFile = "ImmersiveCooking.esp";
    constexpr auto settingsPath = "Data/SKSE/Plugins/ImmersiveCooking.ini";

    struct LoreboxSettings {
        std::wstring heading;
        std::wstring title = L"#E9954A";
        std::wstring cooking = L"#FFCC80";
        std::wstring cooling = L"#9AA0A6";
        std::wstring separator = L"#9AA0A6";
    };

    struct Station {
        std::uint32_t limit{};
        std::vector<RE::BGSKeyword*> recipes;
    };

    struct FeatureToggle {
        const char* key;
        const char* label;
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
        FeatureToggle timedCooking{"CookingTakesTime", "Cooking Takes Time", true};
        FeatureToggle npcCooking{"NPCsMakeMeals", "NPCs Make Meals", true};
        FeatureToggle npcsKeepCollectedFood{"NPCsKeepCollectedFood", "NPCs Keep Collected Food", false};
        FeatureToggle portableCooking{"PortableCooking", "Portable Cooking", true};
        static constexpr std::array featureToggles{
            &Config::timedCooking, &Config::npcCooking, &Config::npcsKeepCollectedFood, &Config::portableCooking
        };
        LoreboxSettings lorebox;
        std::unordered_map<const RE::BGSConstructibleObject*, RE::BGSKeyword*> recipes;
        std::unordered_map<std::string, RE::BGSKeyword*> recipeGroups;
        std::unordered_map<RE::TESBoundObject*, Station> stations;
        std::unordered_map<RE::BGSKeyword*, Station> keywordStations;
        bool Load();
        static void SetFeature(FeatureToggle& toggle, bool enabled);
        bool LoadRecipes(const CSimpleIniA& ini,
                         std::unordered_map<RE::BGSConstructibleObject*, RE::BGSKeyword*>& workbenchKeywords);
        bool LoadStations(const CSimpleIniA& ini);
        const Station* GetStation(RE::TESBoundObject* station) const;
        void ApplyRecipes(RE::TESFurniture* furniture, RE::TESBoundObject* station) const;
        std::uint32_t GetStationLimit(RE::TESBoundObject* station) const;

    private:
        void LoadLoreboxHeading();
    };

    inline Config config;
    constexpr auto presetsPath = "Data/SKSE/Plugins/ImmersiveCooking/presets";
    std::vector<const CSimpleIniA::TKeyVal::value_type*> GetEntries(const CSimpleIniA& ini, const char* section);
}