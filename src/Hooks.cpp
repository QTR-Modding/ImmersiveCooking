#include "Hooks.h"
#include "Manager.h"
#include "NPC.h"
#include "Portable.h"
#include "PortableAnimation.h"
#include "CLibUtilsQTR/Hooks.hpp"


void Cooking::Hooks::FullMessage() {
    RE::SendHUDMessage::ShowHUDMessage(config.translations.Get(stationFullKey).data());
}

bool Cooking::Hooks::ModelReferenceEffectAttachHook::thunk(RE::ModelReferenceEffect* a_effect) {
    const bool attached = func(a_effect);
    if (attached && a_effect->artObject) {
        const auto target = a_effect->target.get();
        if (const auto artwork = a_effect->Get3D(); target && artwork) {
            Portable::OnArtAttached(target.get(), artwork);
        }
    }
    return attached;
}

bool Cooking::Hooks::ActivatePotHook::thunk(RE::TESFurniture* furniture, RE::TESObjectREFR* target,
                                            RE::TESObjectREFR* actor,
                                            std::uint8_t arg, RE::TESBoundObject* object, std::int32_t count) {
    if (actor->IsPlayerRef()) {
        const auto station = Portable::GetSingleton()->GetStation(target);
        if (!station) {
            return false;
        }
        if (station.get() == target) {
            if (const auto a_settings = config.GetStationSettings(furniture)) {
                if (IsFull(station.get(), a_settings->limit)) {
                    FullMessage();
                    return false;
                }
                config.AddRecipeKeywordsToStation(furniture, *a_settings);
            }
        }
    }
    return func(furniture, target, actor, arg, object, count);
}

void Cooking::Hooks::AddOutputHook::thunk(RE::PlayerCharacter* player, RE::TESBoundObject* item,
                                          RE::ExtraDataList* extra,
                                          std::int32_t count, RE::TESObjectREFR* from) {
    if (craft && !craft->received && item == craft->output) {
        if (const auto chest = craft->batchChest.get()) {
            craft->received = true;
            chest->AddObjectToContainer(item, extra, count, from);
            return;
        }
    }
    const auto owner = extra ? extra->GetOwner() : nullptr;
    func(player, item, extra, count, from);
    if (from && owner && !IsBatchItem(item) && item != config.ingredients) {
        NPC::ReportTheft(from, item, count, owner);
    }
}

RE::ObjectRefHandle* Cooking::Hooks::RemoveIngredientHook::thunk(RE::PlayerCharacter* player,
                                                                 RE::ObjectRefHandle& result,
                                                                 RE::TESBoundObject* item, std::int32_t count,
                                                                 RE::ITEM_REMOVE_REASON reason,
                                                                 RE::ExtraDataList* extra,
                                                                 RE::TESObjectREFR* to, const RE::NiPoint3* drop,
                                                                 const RE::NiPoint3* rotate) {
    const auto ingredientsChest = craft && !to && reason == RE::ITEM_REMOVE_REASON::kRemove
                                      ? craft->ingredientsChest.get()
                                      : nullptr;
    if (ingredientsChest) to = ingredientsChest.get();
    return func(player, result, item, count, reason, extra, to, drop, rotate);
}

bool Cooking::Hooks::CreateFoodHook::thunk(const RE::BGSConstructibleObject* recipe) {
    if (!config.timedCooking.enabled.load()) {
        return func(recipe);
    }
    const auto manager = Manager::GetSingleton();
    const auto occupied = RE::PlayerCharacter::GetSingleton()->GetOccupiedFurniture().get();
    const auto station = Portable::GetSingleton()->GetStation(occupied.get());
    if (!station) return func(recipe);
    const auto a_settings = config.GetStationSettings(station->GetBaseObject());
    if (!a_settings) {
        return func(recipe);
    }
    if (IsFull(station.get(), a_settings->limit)) {
        FullMessage();
        return false;
    }
    if (!config.recipes.contains(recipe)) return func(recipe);
    if (craft) return func(recipe);
    craft = manager->Prepare(station.get(), recipe);
    if (!craft) {
        RE::SendHUDMessage::ShowHUDMessage(config.translations.Get(storageUnavailableKey).data());
        return false;
    }
    const auto success = func(recipe);
    const auto finished = std::move(*craft);
    craft.reset();
    if (!success || !finished.received) {
        manager->Discard(finished.fake);
        return success;
    }
    manager->RefreshBatch(finished);
    if (const auto ingredients = PortableAnimation::Available() ? finished.ingredientsChest.get() : nullptr) {
        if (const auto item = Manager::SelectIngredient(ingredients.get())) {
            PortableAnimation::PlayDrop(station.get(), item);
        }
    }
    if (IsFull(station.get(), a_settings->limit)) {
        SKSE::GetTaskInterface()->AddTask(RE::CraftingMenu::QuitMenu);
    }
    return true;
}

bool Cooking::Hooks::Clone3DHook::thunk(RE::TESBoundObject* object, RE::TESObjectREFR* ref) {
    if (ref && ref->GetParentCell() && object->Is(RE::FormType::Misc) && config.GetStationSettings(object) &&
        ref != RE::Inventory3DManager::GetSingleton()->tempRef) {
        return true;
    }
    return func(object, ref);
}

void Cooking::Hooks::StealingFlagsHook::thunk(const RE::BSTArray<RE::ItemList::Item*>& items,
                                              const RE::ContainerMenu::ItemOwner& owner) {
    func(items, owner);
    if (owner.isNPCMode) {
        return;
    }
    RE::TESObjectREFRPtr inventory;
    if (!RE::LookupReferenceByHandle(owner.owner, inventory) ||
        !Manager::GetSingleton()->FindCookingStationForChest(inventory.get())) {
        return;
    }
    for (const auto item : items) {
        if (item->data.owner == owner.owner) {
            NPC::ShowTheftHand(item->data.objDesc, item->obj, "isStealing");
        }
    }
}

void Cooking::Hooks::Install() {
    SKSE::AllocTrampoline(48);

    REL::Relocation craftSite{RELOCATION_ID(50476, 51369), REL::Relocate(0x3A, 0x43)};
    CreateFoodHook::func = craftSite.write_call<5>(CreateFoodHook::thunk);

    REL::Relocation playerTable{RE::VTABLE_PlayerCharacter[0]};
    AddOutputHook::func = playerTable.write_vfunc(0x5A, AddOutputHook::thunk);
    RemoveIngredientHook::func = playerTable.write_vfunc(0x56, RemoveIngredientHook::thunk);

    REL::Relocation furnitureTable{RE::VTABLE_TESFurniture[0]};
    ActivatePotHook::func = furnitureTable.write_vfunc(0x37, ActivatePotHook::thunk);

    REL::Relocation clone3D{RE::TESBoundObject::CLONE_3D, REL::Relocate(0x1EA, 0x30E)};
    Clone3DHook::func = clone3D.write_call<5>(Clone3DHook::thunk);

    REL::Relocation stealingFlags{RE::ContainerMenu::STEALING_FLAGS_CALLER,
                                  RE::ContainerMenu::GetStealingFlagsCallOffset()};
    StealingFlagsHook::func = stealingFlags.write_call<5>(StealingFlagsHook::thunk);

    const REL::Relocation<std::uintptr_t> attach{REL::VariantID(33870, 34666, 0x55EAB0)};
    ModelReferenceEffectAttachHook::func =
        clib_utilsQTR::write_prologue_hook(attach.address(), ModelReferenceEffectAttachHook::thunk);
    if (!ModelReferenceEffectAttachHook::func.address()) {
        logger::error("Could not hook Skyrim's art object attachment function.");
    }
}
