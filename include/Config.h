#pragma once
#include <unordered_set>
#include <ClibUtil/detail/SimpleIni.h>

namespace Cooking {
    inline constexpr auto pluginFile = "CookingTakesTime.esp";

    struct LoreboxColors {
        std::wstring title = L"#E9954A";
        std::wstring cooking = L"#FFCC80";
        std::wstring cooling = L"#9AA0A6";
        std::wstring separator = L"#9AA0A6";
    };

    struct Config {
        RE::TESBoundObject* batch{};
        RE::TESBoundObject* timer{};
        RE::TESBoundObject* ready{};
        RE::TESBoundObject* cooling{};
        RE::TESObjectMISC* ingredients{};
        RE::BGSKeyword* loreKeyword{};
        std::string promptTheme;
        LoreboxColors lorebox;
        std::unordered_set<RE::TESBoundObject*> foods;
        std::unordered_map<RE::TESBoundObject*, std::uint32_t> stationLimits;
        std::unordered_map<RE::BGSKeyword*, std::uint32_t> keywordLimits;
        bool Load();
        bool LoadStations(const CSimpleIniA& ini);
        std::uint32_t GetStationLimit(RE::TESBoundObject* station) const;
    };

    inline Config config;
    constexpr auto presetsPath = "Data/SKSE/Plugins/CookingTakesTime/presets";
    std::vector<const CSimpleIniA::TKeyVal::value_type*> GetEntries(const CSimpleIniA& ini, const char* section);
}