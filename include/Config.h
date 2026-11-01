#pragma once
namespace Cooking {
    struct CookingTime {
        std::string group;
        float hours;
    };
    inline constexpr auto pluginFile = "CookingTakesTime.esp";
    struct Config {
        RE::TESBoundObject* batch{};
        RE::TESBoundObject* timer{};
        RE::TESBoundObject* ready{};
        RE::TESBoundObject* heat{};
        RE::BGSKeyword* loreKeyword{};
        RE::BGSKeyword* cookingKeyword{};
        std::vector<RE::TESBoundObject*> foods;
        std::vector<CookingTime> times;
        bool presetPrepared{};
        std::uint32_t maxJobs{2};
        bool GeneratePreset();
        bool Load();
        bool Supports(RE::TESBoundObject* food) const;
    };
    extern Config config;
}
