#include "Hooks.h"
#include "Manager.h"
#include "NPC.h"
#include "Portable.h"

void Cooking::Hooks::FullMessage() { RE::SendHUDMessage::ShowHUDMessage("This cooking station is full."); }

bool Cooking::Hooks::ActivatePotHook::thunk(RE::TESFurniture* furniture, RE::TESObjectREFR* target,
                                            RE::TESObjectREFR* actor,
                                            std::uint8_t arg, RE::TESBoundObject* object, std::int32_t count) {
    if (actor->IsPlayerRef()) {
        const auto station = Portable::GetSingleton()->GetStation(target);
        if (!station) {
            return false;
        }
        if (IsFull(station.get())) {
            FullMessage();
            return false;
        }
    }
    return func(furniture, target, actor, arg, object, count);
}

void Cooking::Hooks::AddOutputHook::thunk(RE::PlayerCharacter* player, RE::TESBoundObject* item,
                                          RE::ExtraDataList* extra,
                                          std::int32_t count, RE::TESObjectREFR* from) {
    if (craft && !craft->received && item == craft->output) {
        if (const auto chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(
            Manager::GetSingleton()->Storage()->GetChest(craft->fake))) {
            const auto before = CountItems(chest, item);
            craft->received = true;
            chest->AddObjectToContainer(item, extra, count, from);
            const auto accepted = std::clamp(CountItems(chest, item) - before, 0, count);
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
    auto owner = extra ? extra->GetOwner() : nullptr;
    if (!owner && from && from == NPC::returningIngredients) {
        owner = from->GetOwner();
    }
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
    if (!config.timedCooking.load()) {
        return func(recipe);
    }
    auto manager = Manager::GetSingleton();
    const auto occupied = RE::PlayerCharacter::GetSingleton()->GetOccupiedFurniture().get();
    const auto station = Portable::GetSingleton()->GetStation(occupied.get());
    if (!station) return func(recipe);
    const auto limit = config.GetStationLimit(station->GetBaseObject());
    if (!limit) return func(recipe);
    if (CountBatches(station.get()) >= limit) {
        FullMessage();
        return false;
    }
    if (!config.recipes.contains(recipe)) return func(recipe);
    if (craft) return func(recipe);
    craft = manager->Prepare(station.get(), recipe);
    if (!craft) {
        RE::SendHUDMessage::ShowHUDMessage("Cooking storage could not be prepared.");
        return false;
    }
    craft->output = recipe->createdItem->As<RE::TESBoundObject>();
    const auto success = func(recipe);
    auto finished = std::move(*craft);
    craft.reset();
    if (!success || !finished.received) {
        manager->Discard(finished.fake);
        return success;
    }
    manager->RefreshBatch(finished);
    if (CountBatches(station.get()) >= limit) SKSE::GetTaskInterface()->AddTask(RE::CraftingMenu::QuitMenu);
    return true;
}

bool Cooking::Hooks::CloneCookwareHook::thunk(RE::TESBoundObject* object, RE::TESObjectREFR* ref) {
    if (ref && ref->GetParentCell() && object->Is(RE::FormType::Misc) && config.GetStationLimit(object) &&
        ref != RE::Inventory3DManager::GetSingleton()->tempRef) {
        return true;
    }
    return func(object, ref);
}

void Cooking::Hooks::CloneCookwareHook::Install() {
    constexpr REL::VariantID clone3D{17274, 17667, 0x233740};
    constexpr REL::VariantID cloneCheck{14662, 14839, 0x1ABB50};
    constexpr auto checkOffsetSE = 0x1EA;
    constexpr auto checkOffsetAE = 0x30E;
    constexpr auto patternSE = REL::make_pattern<"A8 01 75 3B 48 8B D6 49 8B CF E8 ?? ?? ?? ?? 84 C0 75 2C">();
    constexpr auto patternAE = REL::make_pattern<"A8 01 0F 85 46 FE FF FF 48 8B D7 49 8B CF E8 ?? ?? ?? ?? 84 C0 0F 85 33 FE FF FF">();
    const REL::Relocation site{clone3D, REL::Relocate(checkOffsetSE, checkOffsetAE)};
    const auto address = site.address();
    const auto matches = REL::Module::IsAE() ? patternAE.match(address - 14) : patternSE.match(address - 10);
    if (!matches) {
        logger::warn("Could not install the cookware clone hook.");
        return;
    }

    constexpr auto callSize = 5;
    const auto next = address + callSize;
    const auto displacement = static_cast<std::int32_t>(cloneCheck.address() - next);
    std::int32_t currentDisplacement;
    std::memcpy(&currentDisplacement, reinterpret_cast<const void*>(next - sizeof(currentDisplacement)),
                sizeof(currentDisplacement));
    if (currentDisplacement != displacement) {
        logger::warn("The cookware clone check has been replaced.");
        return;
    }

    func = cloneCheck.address();
    SKSE::GetTrampoline().write_call<callSize>(address, thunk);
}

bool Cooking::Hooks::Install() {
    constexpr auto craftOffsetSE = 0x3A;
    constexpr auto craftOffsetAE = 0x43;
    REL::Relocation site{RELOCATION_ID(50476, 51369), REL::Relocate(craftOffsetSE, craftOffsetAE)};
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
    REL::Relocation playerTable{RE::VTABLE_PlayerCharacter[0]};
    AddOutputHook::func = playerTable.write_vfunc(addObjectToContainerIndex, AddOutputHook::thunk);
    RemoveIngredientHook::func = playerTable.write_vfunc(removeItemIndex, RemoveIngredientHook::thunk);
    REL::Relocation furnitureTable{RE::VTABLE_TESFurniture[0]};
    ActivatePotHook::func = furnitureTable.write_vfunc(activateIndex, ActivatePotHook::thunk);
    CloneCookwareHook::Install();
    return true;
}