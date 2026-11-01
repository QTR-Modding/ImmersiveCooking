#include "Hooks.h"

#include "Jobs.h"
namespace Cooking::Hooks {
    namespace {
        std::optional<CraftContext> craft;
        using Create = bool (*)(const RE::BGSConstructibleObject*);
        REL::Relocation<Create> create;
        using Add = void (*)(RE::PlayerCharacter*, RE::TESBoundObject*, RE::ExtraDataList*, std::int32_t,
                             RE::TESObjectREFR*);
        REL::Relocation<Add> add;
        using Remove = RE::ObjectRefHandle* (*)(RE::PlayerCharacter*, RE::ObjectRefHandle&, RE::TESBoundObject*,
                                                std::int32_t, RE::ITEM_REMOVE_REASON, RE::ExtraDataList*,
                                                RE::TESObjectREFR*, const RE::NiPoint3*, const RE::NiPoint3*);
        REL::Relocation<Remove> remove;
        using Activate = bool (*)(RE::TESFurniture*, RE::TESObjectREFR*, RE::TESObjectREFR*, std::uint8_t,
                                  RE::TESBoundObject*, std::int32_t);
        REL::Relocation<Activate> activate;
        void FullMessage() { RE::SendHUDMessage::ShowHUDMessage("This cooking pot is full."); }
        bool ActivatePot(RE::TESFurniture* furniture, RE::TESObjectREFR* target, RE::TESObjectREFR* actor,
                         std::uint8_t arg, RE::TESBoundObject* object, std::int32_t count) {
            if (Jobs::Get().Active() && actor->IsPlayerRef() && config.SupportsStation(target) && Jobs::Get().Full(target)) {
                FullMessage();
                return false;
            }
            return activate(furniture, target, actor, arg, object, count);
        }
        void AddOutput(RE::PlayerCharacter* player, RE::TESBoundObject* item, RE::ExtraDataList* extra,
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
                        if (count > accepted) add(player, item, nullptr, count - accepted, from);
                        craft->received = false;
                        RE::DebugMessageBox(
                            "Cooking storage rejected the food; the crafted result was returned to you.");
                        logger::error("Cooking storage accepted {} of {} output items.", accepted, count);
                    }
                    return;
                }
            }
            add(player, item, extra, count, from);
        }
        RE::ObjectRefHandle* RemoveIngredient(RE::PlayerCharacter* player, RE::ObjectRefHandle& result,
                                              RE::TESBoundObject* item, std::int32_t count,
                                              RE::ITEM_REMOVE_REASON reason, RE::ExtraDataList* extra,
                                              RE::TESObjectREFR* to, const RE::NiPoint3* drop,
                                              const RE::NiPoint3* rotate) {
            const bool consuming = craft && !to && reason == RE::ITEM_REMOVE_REASON::kRemove;
            const auto before = consuming ? CountItems(player, item) : 0;
            auto returned = remove(player, result, item, count, reason, extra, to, drop, rotate);
            if (consuming) Jobs::Get().AddIngredient(craft->job, item, before - CountItems(player, item));
            return returned;
        }
        bool CreateFood(const RE::BGSConstructibleObject* recipe) {
            auto& manager = Jobs::Get();
            if (!manager.Active()) return create(recipe);
            const auto station = RE::PlayerCharacter::GetSingleton()->GetOccupiedFurniture().get();
            if (!station || !config.SupportsStation(station.get())) return create(recipe);
            if (manager.Full(station.get())) {
                FullMessage();
                return false;
            }
            if (recipe->benchKeyword != config.cookingKeyword) return create(recipe);
            const auto output = recipe->createdItem ? recipe->createdItem->As<RE::TESBoundObject>() : nullptr;
            if (!config.Supports(output)) return create(recipe);
            if (craft) return create(recipe);
            auto prepared = manager.Prepare(station.get());
            if (!prepared) {
                RE::SendHUDMessage::ShowHUDMessage("Cooking storage could not be prepared.");
                return false;
            }
            craft = CraftContext{std::move(*prepared), output, false};
            const auto success = create(recipe);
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
            if (manager.Full(station.get()))
                RE::UIMessageQueue::GetSingleton()->AddMessage(RE::CraftingMenu::MENU_NAME, RE::UI_MESSAGE_TYPE::kHide,
                                                               nullptr);
            return true;
        }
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
        create = site.write_call<5>(CreateFood);
        REL::Relocation<std::uintptr_t> playerTable{RE::VTABLE_PlayerCharacter[0]};
        add = playerTable.write_vfunc(addObjectToContainerIndex, AddOutput);
        remove = playerTable.write_vfunc(removeItemIndex, RemoveIngredient);
        REL::Relocation<std::uintptr_t> furnitureTable{RE::VTABLE_TESFurniture[0]};
        activate = furnitureTable.write_vfunc(activateIndex, ActivatePot);
        return true;
    }
}
