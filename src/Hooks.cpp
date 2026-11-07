#include "Hooks.h"

#include "Jobs.h"
namespace Cooking::Hooks {
    namespace {
        std::optional<CraftContext> craft;
        void FullMessage() { RE::SendHUDMessage::ShowHUDMessage("This cooking station is full."); }
    }
    bool ActivatePotHook::thunk(RE::TESFurniture* furniture, RE::TESObjectREFR* target, RE::TESObjectREFR* actor,
                                std::uint8_t arg, RE::TESBoundObject* object, std::int32_t count) {
        if (actor->IsPlayerRef()) {
            const auto limit = config.GetStationLimit(furniture);
            if (limit && Jobs::Get().Full(target, limit)) {
                FullMessage();
                return false;
            }
        }
        return func(furniture, target, actor, arg, object, count);
    }
    void AddOutputHook::thunk(RE::PlayerCharacter* player, RE::TESBoundObject* item, RE::ExtraDataList* extra,
                              std::int32_t count, RE::TESObjectREFR* from) {
        if (craft && !craft->received && item == craft->output) {
            if (const auto chest = craft->job.chest.get()) {
                const auto before = CountItems(chest.get(), item);
                craft->received = true;
                chest->AddObjectToContainer(item, extra, count, from);
                const auto accepted = std::clamp(CountItems(chest.get(), item) - before, 0, count);
                if (accepted != count) {
                    if (accepted > 0)
                        chest->RemoveItem(item, accepted, RE::ITEM_REMOVE_REASON::kRemove, nullptr, player);
                    if (count > accepted) func(player, item, nullptr, count - accepted, from);
                    craft->received = false;
                    RE::DebugMessageBox(
                        "Cooking storage rejected the food; the crafted result was returned to you.");
                    logger::error("Cooking storage accepted {} of {} output items.", accepted, count);
                }
                return;
            }
        }
        func(player, item, extra, count, from);
    }
    RE::ObjectRefHandle* RemoveIngredientHook::thunk(RE::PlayerCharacter* player, RE::ObjectRefHandle& result,
                                                   RE::TESBoundObject* item, std::int32_t count,
                                                   RE::ITEM_REMOVE_REASON reason, RE::ExtraDataList* extra,
                                                   RE::TESObjectREFR* to, const RE::NiPoint3* drop,
                                                   const RE::NiPoint3* rotate) {
        const bool consuming = craft && !to && reason == RE::ITEM_REMOVE_REASON::kRemove;
        const auto before = consuming ? CountItems(player, item) : 0;
        auto returned = func(player, result, item, count, reason, extra, to, drop, rotate);
        if (consuming) Jobs::Get().AddIngredient(craft->job, item, before - CountItems(player, item));
        return returned;
    }
    bool CreateFoodHook::thunk(const RE::BGSConstructibleObject* recipe) {
        auto& manager = Jobs::Get();
        const auto station = RE::PlayerCharacter::GetSingleton()->GetOccupiedFurniture().get();
        if (!station) return func(recipe);
        const auto limit = config.GetStationLimit(station->GetBaseObject()->As<RE::TESFurniture>());
        if (!limit) return func(recipe);
        if (manager.Full(station.get(), limit)) {
            FullMessage();
            return false;
        }
        if (recipe->benchKeyword != config.cookingKeyword && recipe->benchKeyword != config.ovenKeyword)
            return func(recipe);
        const auto output = recipe->createdItem ? recipe->createdItem->As<RE::TESBoundObject>() : nullptr;
        if (!config.Supports(output)) return func(recipe);
        if (craft) return func(recipe);
        auto prepared = manager.Prepare(station.get());
        if (!prepared) {
            RE::SendHUDMessage::ShowHUDMessage("Cooking storage could not be prepared.");
            return false;
        }
        craft = CraftContext{std::move(*prepared), output, false};
        const auto success = func(recipe);
        auto finished = std::move(*craft);
        craft.reset();
        if (!success || !finished.received) {
            manager.Discard(std::move(finished.job));
            return success;
        }
        const auto chest = finished.job.chest.get();
        manager.Storage()->Rename(finished.job.fake, std::format("{} (Cooking)", output->GetName()).c_str());
        manager.Storage()->Refresh(chest->GetFormID());
        manager.Commit(std::move(finished.job));
        if (manager.Full(station.get(), limit)) RE::CraftingMenu::QuitMenu();
        return true;
    }
    bool Install() {
        const auto version = REL::Module::get().version();
        if (version != SKSE::RUNTIME_SSE_1_5_97 && version != SKSE::RUNTIME_SSE_1_6_1170) {
            logger::error("Cooking Takes Time supports Skyrim 1.5.97 and 1.6.1170.");
            return false;
        }
        constexpr auto craftOffsetSE = 0x3A;
        constexpr auto craftOffsetAE = 0x43;
        REL::Relocation<std::uintptr_t> site{RELOCATION_ID(50476, 51369), REL::Relocate(craftOffsetSE, craftOffsetAE)};
        constexpr auto callOpcode = std::byte{0xE8};
        if (*reinterpret_cast<const std::byte*>(site.address()) != callOpcode) {
            logger::error("Crafting callsite has been replaced by another hook.");
            return false;
        }
        constexpr std::size_t trampolineSize = 32;
        constexpr std::size_t addObjectToContainerIndex = 0x5A;
        constexpr std::size_t removeItemIndex = 0x56;
        constexpr std::size_t activateIndex = 0x37;
        SKSE::AllocTrampoline(trampolineSize);
        CreateFoodHook::func = site.write_call<5>(CreateFoodHook::thunk);
        REL::Relocation<std::uintptr_t> playerTable{RE::VTABLE_PlayerCharacter[0]};
        AddOutputHook::func = playerTable.write_vfunc(addObjectToContainerIndex, AddOutputHook::thunk);
        RemoveIngredientHook::func = playerTable.write_vfunc(removeItemIndex, RemoveIngredientHook::thunk);
        REL::Relocation<std::uintptr_t> furnitureTable{RE::VTABLE_TESFurniture[0]};
        ActivatePotHook::func = furnitureTable.write_vfunc(activateIndex, ActivatePotHook::thunk);
        return true;
    }
}
