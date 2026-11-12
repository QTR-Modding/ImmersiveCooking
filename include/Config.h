#pragma once
#include <unordered_set>
#include <ClibUtil/detail/SimpleIni.h>

namespace Cooking {
    constexpr auto pluginFile = "ImmersiveCooking.esp";
    constexpr auto settingsPath = "Data/SKSE/Plugins/ImmersiveCooking.ini";

    struct LoreboxColors {
        std::wstring title = L"#E9954A";
        std::wstring cooking = L"#FFCC80";
        std::wstring cooling = L"#9AA0A6";
        std::wstring separator = L"#9AA0A6";
    };

    struct Station {
        std::uint32_t limit{};
        std::vector<RE::BGSKeyword*> recipes;
    };

    struct Config {
        RE::TESBoundObject* batch{};
        RE::TESBoundObject* timer{};
        RE::TESBoundObject* ready{};
        RE::TESBoundObject* cooling{};
        RE::TESObjectMISC* ingredients{};
        RE::BGSKeyword* loreKeyword{};
        std::atomic_bool timedCooking{true};
        std::atomic_bool npcCooking{true};
        std::atomic_bool portableCooking{true};
        std::atomic_bool npcsKeepCollectedFood{false};
        std::string promptTheme;
        LoreboxColors lorebox;
        std::unordered_map<const RE::BGSConstructibleObject*, RE::BGSKeyword*> recipes;
        std::unordered_map<std::string, RE::BGSKeyword*> recipeGroups;
        std::unordered_map<RE::TESBoundObject*, Station> stations;
        std::unordered_map<RE::BGSKeyword*, Station> keywordStations;
        bool Load();
        void SetTimedCooking(bool enabled);
        void SetNPCCooking(bool enabled);
        void SetPortableCooking(bool enabled);
        void SetNPCsKeepCollectedFood(bool enabled);
        bool LoadRecipes(const CSimpleIniA& ini,
                         std::unordered_map<RE::BGSConstructibleObject*, RE::BGSKeyword*>& workbenchKeywords);
        bool LoadStations(const CSimpleIniA& ini);
        const Station* GetStation(RE::TESBoundObject* station) const;
        void ApplyRecipes(RE::TESFurniture* furniture, RE::TESBoundObject* station) const;
        std::uint32_t GetStationLimit(RE::TESBoundObject* station) const;

    private:
        static void SaveFeature(const char* key, bool enabled);
    };

    inline Config config;
    constexpr auto presetsPath = "Data/SKSE/Plugins/ImmersiveCooking/presets";
    std::vector<const CSimpleIniA::TKeyVal::value_type*> GetEntries(const CSimpleIniA& ini, const char* section);
}