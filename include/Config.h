#pragma once
#include <unordered_set>
#include <ClibUtil/detail/SimpleIni.h>

namespace Cooking {
    inline constexpr auto pluginFile = "CookingTakesTime.esp";

    struct Config {
        RE::TESBoundObject* batch{};
        RE::TESBoundObject* timer{};
        RE::TESBoundObject* ready{};
        RE::TESObjectMISC* ingredients{};
        RE::BGSKeyword* loreKeyword{};
        std::unordered_set<RE::TESBoundObject*> foods;
        std::unordered_map<RE::TESFurniture*, std::uint32_t> stationLimits;
        std::unordered_map<RE::BGSKeyword*, std::uint32_t> keywordLimits;
        bool Load();
        bool LoadStations(const CSimpleIniA& ini);
        bool Supports(RE::TESBoundObject* food) const;
        std::uint32_t GetStationLimit(RE::TESFurniture* furniture) const;
    };

    inline Config config;
    constexpr auto presetsPath = "Data/SKSE/Plugins/CookingTakesTime/presets";
    std::vector<const CSimpleIniA::TKeyVal::value_type*> GetEntries(const CSimpleIniA& ini, const char* section);
}