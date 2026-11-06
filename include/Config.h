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
        std::uint32_t maxJobs{2};
        bool Load();
        bool Supports(RE::TESBoundObject* food) const;
        bool SupportsStation(RE::TESObjectREFR* station) const;
    };
    extern Config config;
}
