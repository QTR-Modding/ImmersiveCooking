#pragma once
#include <ClibUtil/rng.hpp>

namespace Cooking::NPC {
    inline std::unordered_map<RE::TESFurniture*, std::vector<RE::BGSConstructibleObject*>> recipes;
    inline clib_util::RNG<> random;

    RE::TESNPC* GetOwner(RE::Actor* actor);
    RE::BGSConstructibleObject* SelectRecipe(RE::Actor* actor, RE::TESFurniture* furniture);
    void AddOwnedItem(RE::TESObjectREFR* inventory, RE::TESBoundObject* item, std::int32_t count, RE::TESNPC* owner);
    void CollectFood(RE::Actor* actor, RE::TESObjectREFR* chest, RE::TESNPC* owner);
    void ReportTheft(RE::TESObjectREFR* from, RE::TESBoundObject* item, std::int32_t count, RE::TESForm* owner);
    RE::ActorHandle FindUser(RE::TESObjectREFR* station);
    void UpdateNPC(RE::Actor* actor, RE::TESObjectREFR* station);
}
