#pragma once
namespace Cooking {
    inline constexpr auto pluginFile = "CookingTakesTime.esp";
    struct Config {
        RE::TESBoundObject* batch{};
        RE::TESBoundObject* timer{};
        RE::TESBoundObject* ready{};
        RE::BGSKeyword* cookingKeyword{};
        RE::BGSKeyword* loreKeyword{};
        std::vector<RE::TESBoundObject*> foods;
        std::unordered_map<RE::TESBoundObject*, std::uint32_t> stationLimits;
        bool Load();
        bool LoadStations();
        bool Supports(RE::TESBoundObject* food) const;
        bool SupportsStation(RE::TESObjectREFR* station) const;
    };
    extern Config config;
}
