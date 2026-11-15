#include "NPC.h"
#include "Manager.h"

RE::TESNPC* Cooking::NPC::GetOwner(RE::Actor* actor) {
    if (const auto leveled = actor->extraList.GetByType<RE::ExtraLeveledCreature>();
        leveled && leveled->originalBase) {
        return leveled->originalBase->As<RE::TESNPC>();
    }
    return actor->GetActorBase();
}

const RE::BGSConstructibleObject* Cooking::NPC::SelectRecipe(RE::Actor* actor, RE::TESFurniture* furniture) {
    const auto [it, inserted] = recipes.try_emplace(furniture);
    auto& candidates = it->second;
    if (inserted) {
        for (const auto recipe : config.recipes | std::views::keys) {
            if (recipe->data.numConstructed && recipe->CanBeCreatedOnWorkbench(furniture, false)) {
                candidates.push_back(recipe);
            }
        }
    }
    auto remaining = candidates.size();
    while (remaining) {
        const auto index = random.generate<std::size_t>(0, --remaining);
        const auto recipe = candidates[index];
        std::swap(candidates[index], candidates[remaining]);
        if (recipe->conditions.IsTrue(actor, actor)) {
            return recipe;
        }
    }
    return nullptr;
}

bool Cooking::NPC::CollectFood(RE::Actor* actor, RE::TESObjectREFR* chest, const RE::TESNPC* owner) {
    const auto destination = config.npcsKeepCollectedFood.enabled.load() ? actor : nullptr;
    bool collected = false;
    for (const auto& [item, entry] : chest->GetInventory()) {
        if (entry.first <= 0 || IsBatchItem(item) || !entry.second->extraLists) {
            continue;
        }
        for (const auto instance : *entry.second->extraLists) {
            if (instance && instance->GetOwner() == owner) {
                collected = collected || IsBatchOutput(item);
                chest->RemoveItem(item, instance->GetCount(), RE::ITEM_REMOVE_REASON::kRemove, instance, destination);
            }
        }
    }
    return collected;
}

RE::TESObjectREFR* Cooking::NPC::GetTheftStation(const RE::TESObjectREFR* inventory) {
    const auto storage = Manager::GetSingleton()->Storage();
    const auto station = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetLinkedForm(inventory->GetFormID()));
    const auto furniture = station ? station->GetBaseObject()->As<RE::TESFurniture>() : nullptr;
    return furniture && config.GetStationLimit(furniture) ? station : nullptr;
}

bool Cooking::NPC::IsTheft(RE::TESForm* owner, const std::int32_t value) {
    return owner && !RE::PlayerCharacter::GetSingleton()->IsAllowedToTakeItem(owner, value);
}

void Cooking::NPC::ShowTheftHand(const RE::InventoryEntryData* entry, RE::GFxValue& row, const char* flag) {
    if (entry->countDelta <= 0 || !entry->extraLists || !IsBatchOutput(entry->object) || IsBatchItem(entry->object)) {
        return;
    }
    const auto value = entry->object->GetGoldValue();
    auto remaining = entry->countDelta;
    for (const auto instance : *entry->extraLists) {
        if (!instance || !IsTheft(instance->GetOwner(), value)) {
            return;
        }
        remaining -= instance->GetCount();
    }
    if (remaining == 0 && !row.SetMember(flag, RE::GFxValue(true))) {
        logger::trace("Could not set the cooking theft indicator.");
    }
}

void Cooking::NPC::ReportTheft(const RE::TESObjectREFR* from, RE::TESBoundObject* item, std::int32_t count,
                               RE::TESForm* owner) {
    const auto target = GetTheftStation(from);
    if (!target) {
        return;
    }
    const auto value = item->GetGoldValue();
    if (!IsTheft(owner, value)) {
        return;
    }
    const auto handle = target->GetHandle();
    SKSE::GetTaskInterface()->AddTask([handle, owner, item, count, total = value * count] {
        if (const auto a_target = handle.get()) {
            RE::PlayerCharacter::GetSingleton()->StealAlarm(a_target.get(), item, count, total, owner, true);
        }
    });
}

RE::ActorHandle Cooking::NPC::FindUser(RE::TESObjectREFR* station) {
    if (const auto markers = station->extraList.GetByType<RE::ExtraUsedMarkers>()) {
        for (const auto& marker : markers->usedMarkers) {
            if (const auto actor = marker.actorinMarker.get();
                actor && !actor->IsPlayerRef() && actor->GetOccupiedFurniture() == station->GetHandle()) {
                return marker.actorinMarker;
            }
        }
    }
    return {};
}

void Cooking::NPC::UpdateNPC(RE::Actor* actor, RE::TESObjectREFR* station, const CookingTrigger trigger) {
    const auto furniture = station->GetBaseObject()->As<RE::TESFurniture>();
    if (!furniture) {
        return;
    }
    if (const auto limit = config.GetStationLimit(furniture); !limit) {
        return;
    }
    const auto owner = GetOwner(actor);
    if (!owner || owner->IsDynamicForm()) {
        logger::warn("NPC {:08X} has no persistent ownership form.", actor->GetFormID());
        return;
    }
    const auto manager = Manager::GetSingleton();
    const auto storage = manager->Storage();
    const auto stationChest = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetChest(station->GetFormID()));
    const bool collected = stationChest && CollectFood(actor, stationChest, owner);
    if ((trigger == CookingTrigger::BatchFinished && !collected) ||
        !config.npcCooking.enabled.load() || IsFull(station)) {
        return;
    }
    const auto recipe = SelectRecipe(actor, furniture);
    if (!recipe) {
        return;
    }
    const auto output = recipe->createdItem->As<RE::TESBoundObject>();
    if (!config.timedCooking.enabled.load()) {
        actor->AddObjectToContainer(output, nullptr, recipe->data.numConstructed, nullptr);
        return;
    }
    auto batch = manager->Prepare(station, recipe, owner);
    if (!batch) {
        logger::error("Could not prepare NPC cooking storage at {:08X}.", station->GetFormID());
        return;
    }
    const auto chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetChest(batch->fake));
    const auto ingredients = batch->ingredientsChest.get();
    for (const auto entry : std::span(recipe->requiredItems.containerObjects,
                                      recipe->requiredItems.numContainerObjects)) {
        ingredients->AddObjectToContainer(entry->obj, nullptr, std::abs(entry->count), nullptr);
    }
    batch->output = output;
    chest->AddObjectToContainer(batch->output, nullptr, recipe->data.numConstructed, nullptr);
    if (CountItems(chest, batch->output) != recipe->data.numConstructed) {
        manager->Discard(batch->fake);
        logger::error("NPC cooking storage rejected recipe {:08X}.", recipe->GetFormID());
        return;
    }
    manager->RefreshBatch(*batch);
    storage->Refresh(storage->GetChest(station->GetFormID()));
}

RE::BSEventNotifyControl Cooking::Manager::ProcessEvent(const RE::TESFurnitureEvent* event,
                                                        RE::BSTEventSource<RE::TESFurnitureEvent>*) {
    if (!event || event->type != RE::TESFurnitureEvent::FurnitureEventType::kEnter ||
        !event->actor || event->actor->IsPlayerRef() || !event->targetFurniture) {
        return RE::BSEventNotifyControl::kContinue;
    }
    const auto actor = event->actor->CreateRefHandle();
    const auto station = event->targetFurniture->CreateRefHandle();
    SKSE::GetTaskInterface()->AddTask([actor, station] {
        const auto npc = actor.get();
        const auto furniture = station.get();
        if (npc && furniture && npc->As<RE::Actor>()->GetOccupiedFurniture() == station) {
            NPC::UpdateNPC(npc->As<RE::Actor>(), furniture.get(), NPC::CookingTrigger::FurnitureEnter);
        }
    });
    return RE::BSEventNotifyControl::kContinue;
}