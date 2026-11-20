#pragma once
#include "Config.h"
#include <ClibUtil/rng.hpp>

namespace Cooking::NPC {
    inline std::unordered_map<RE::TESFurniture*, std::vector<const RE::BGSConstructibleObject*>> recipes;
    inline clib_util::RNG<> random;

    enum class CookingTrigger {
        FurnitureEnter,
        BatchFinished
    };

    RE::TESNPC* GetOwner(RE::Actor* actor);
    const RE::BGSConstructibleObject* SelectRecipe(RE::Actor* actor, RE::TESFurniture* furniture,
                                                   const StationSettings& settings);
    bool CollectFood(RE::Actor* actor, RE::TESObjectREFR* chest, const RE::TESNPC* owner);
    bool IsTheft(RE::TESForm* owner, std::int32_t value);
    void ShowTheftHand(const RE::InventoryEntryData* entry, RE::GFxValue& row, const char* flag);
    void ReportTheft(const RE::TESObjectREFR* from, RE::TESBoundObject* item, std::int32_t count, RE::TESForm* owner);
    RE::NiPointer<RE::Actor> FindUser(RE::TESObjectREFR* station);
    void UpdateNPC(RE::Actor* actor, RE::TESObjectREFR* station, CookingTrigger trigger);
}