#pragma once
#include "Manager.h"

namespace Cooking::Hooks {
    inline std::optional<CraftContext> craft;
    void FullMessage();
    void Install();

    struct PlayerCharacterUpdateHook {
        static void thunk(RE::PlayerCharacter* player, float a_delta);
        static inline REL::Relocation<decltype(thunk)> func;
    };

    struct StealingFlagsHook {
        static void thunk(const RE::BSTArray<RE::ItemList::Item*>& items, const RE::ContainerMenu::ItemOwner& owner);
        static inline REL::Relocation<decltype(thunk)> func;
    };

    struct Clone3DHook {
        static bool thunk(RE::TESBoundObject* object, RE::TESObjectREFR* ref);
        static inline REL::Relocation<decltype(thunk)> func;
    };

    struct CreateFoodHook {
        static bool thunk(const RE::BGSConstructibleObject* recipe);
        static inline REL::Relocation<decltype(thunk)> func;
    };

    struct AddOutputHook {
        static void thunk(RE::PlayerCharacter* player, RE::TESBoundObject* item, RE::ExtraDataList* extra,
                          std::int32_t count, RE::TESObjectREFR* from);
        static inline REL::Relocation<decltype(thunk)> func;
    };

    struct RemoveIngredientHook {
        static RE::ObjectRefHandle* thunk(RE::PlayerCharacter* player, RE::ObjectRefHandle& result,
                                          RE::TESBoundObject* item, std::int32_t count,
                                          RE::ITEM_REMOVE_REASON reason, RE::ExtraDataList* extra,
                                          RE::TESObjectREFR* to, const RE::NiPoint3* drop,
                                          const RE::NiPoint3* rotate);
        static inline REL::Relocation<decltype(thunk)> func;
    };

    struct ActivatePotHook {
        static bool thunk(RE::TESFurniture* furniture, RE::TESObjectREFR* target, RE::TESObjectREFR* actor,
                          std::uint8_t arg, RE::TESBoundObject* object, std::int32_t count);
        static inline REL::Relocation<decltype(thunk)> func;
    };
}
