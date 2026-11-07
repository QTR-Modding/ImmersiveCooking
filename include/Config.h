#pragma once
#include <ClibUtil/detail/SimpleIni.h>
namespace Cooking {
    inline constexpr auto pluginFile = "CookingTakesTime.esp";
    struct Config {
        RE::TESBoundObject* batch{};
        RE::TESBoundObject* timer{};
        RE::TESBoundObject* ready{};
        RE::BGSKeyword* cookingKeyword{};
        RE::BGSKeyword* ovenKeyword{};
        RE::BGSKeyword* loreKeyword{};
        std::vector<RE::TESBoundObject*> foods;
        std::unordered_map<RE::TESFurniture*, std::uint32_t> stationLimits;
        std::unordered_map<RE::BGSKeyword*, std::uint32_t> keywordLimits;
        bool Load();
        bool LoadStations(const CSimpleIniA& ini);
        bool Supports(RE::TESBoundObject* food) const;
        std::uint32_t GetStationLimit(RE::TESFurniture* furniture) const;
    };
    extern Config config;
}
