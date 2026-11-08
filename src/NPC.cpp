#include "NPC.h"
#include "Manager.h"

RE::TESNPC* Cooking::NPC::GetOwner(RE::Actor* actor) {
    if (const auto leveled = actor->extraList.GetByType<RE::ExtraLeveledCreature>();
        leveled && leveled->originalBase) {
        return leveled->originalBase->As<RE::TESNPC>();
    }
    return actor->GetActorBase();
}

RE::BGSConstructibleObject* Cooking::NPC::SelectRecipe(RE::Actor* actor, RE::TESFurniture* furniture) {
    const auto [it, inserted] = recipes.try_emplace(furniture);
    auto& candidates = it->second;
    if (inserted) {
        for (const auto recipe : RE::TESDataHandler::GetSingleton()->GetFormArray<RE::BGSConstructibleObject>()) {
            if (recipe && recipe->createdItem && recipe->data.numConstructed &&
                recipe->CanBeCreatedOnWorkbench(furniture, false) &&
                config.foods.contains(recipe->createdItem->As<RE::TESBoundObject>())) {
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

void Cooking::NPC::AddOwnedItem(RE::TESObjectREFR* inventory, RE::TESBoundObject* item,
                               std::int32_t count, RE::TESNPC* owner) {
    while (count > 0) {
        const auto stackCount = std::min<std::int32_t>(count, std::numeric_limits<std::int16_t>::max());
        const auto instance = CreateOwnership(owner);
        instance->SetCount(static_cast<std::uint16_t>(stackCount));
        inventory->AddObjectToContainer(item, instance, stackCount, nullptr);
        count -= stackCount;
    }
}

void Cooking::NPC::CollectFood(RE::Actor* actor, RE::TESObjectREFR* chest, RE::TESNPC* owner) {
    for (const auto& [item, entry] : chest->GetInventory()) {
        if (entry.first <= 0 || IsBatchItem(item) || !entry.second->extraLists) {
            continue;
        }
        for (const auto instance : *entry.second->extraLists) {
            if (instance && instance->GetOwner() == owner) {
                chest->RemoveItem(item, instance->GetCount(), RE::ITEM_REMOVE_REASON::kRemove, instance, actor);
            }
        }
    }
}

void Cooking::NPC::ReportTheft(RE::TESObjectREFR* from, RE::TESBoundObject* item, std::int32_t count,
                                RE::TESForm* owner) {
    const auto storage = Manager::GetSingleton()->Storage();
    const auto station = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetLinkedForm(from->GetFormID()));
    if (!station) {
        return;
    }
    const auto furniture = station->GetBaseObject()->As<RE::TESFurniture>();
    if (!furniture || !config.GetStationLimit(furniture)) {
        return;
    }
    const auto value = item->GetGoldValue();
    if (RE::PlayerCharacter::GetSingleton()->IsAllowedToTakeItem(owner, value)) {
        return;
    }
    const auto handle = station->GetHandle();
    SKSE::GetTaskInterface()->AddTask([handle, owner, count, total = value * count] {
        if (const auto target = handle.get()) {
            // Cancellation can delete the batch form before this task runs.
            RE::PlayerCharacter::GetSingleton()->StealAlarm(target.get(), nullptr, count, total, owner, true);
        }
    });
}

RE::ActorHandle Cooking::NPC::FindUser(RE::TESObjectREFR* station) {
    if (const auto markers = station->extraList.GetByType<RE::ExtraUsedMarkers>()) {
        for (const auto& marker : markers->usedMarkers) {
            const auto actor = marker.actorinMarker.get();
            if (actor && !actor->IsPlayerRef() && actor->GetOccupiedFurniture() == station->GetHandle()) {
                return marker.actorinMarker;
            }
        }
    }
    return {};
}

void Cooking::NPC::UpdateNPC(RE::Actor* actor, RE::TESObjectREFR* station) {
    const auto furniture = station->GetBaseObject()->As<RE::TESFurniture>();
    if (!furniture) {
        return;
    }
    const auto limit = config.GetStationLimit(furniture);
    if (!limit) {
        return;
    }
    const auto owner = GetOwner(actor);
    if (!owner || owner->IsDynamicForm()) {
        logger::warn("NPC {:08X} has no persistent ownership form.", actor->GetFormID());
        return;
    }
    const auto manager = Manager::GetSingleton();
    const auto storage = manager->Storage();
    if (const auto chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetChest(station->GetFormID()))) {
        CollectFood(actor, chest, owner);
    }
    if (CountBatches(station) >= limit) {
        return;
    }
    const auto recipe = SelectRecipe(actor, furniture);
    if (!recipe) {
        return;
    }
    auto batch = manager->Prepare(station, owner);
    if (!batch) {
        logger::error("Could not prepare NPC cooking storage at {:08X}.", station->GetFormID());
        return;
    }
    const auto chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetChest(batch->fake));
    const auto ingredients = batch->ingredientsChest.get();
    for (const auto entry : std::span(recipe->requiredItems.containerObjects, recipe->requiredItems.numContainerObjects)) {
        AddOwnedItem(ingredients.get(), entry->obj, std::abs(entry->count), owner);
    }
    batch->output = recipe->createdItem->As<RE::TESBoundObject>();
    AddOwnedItem(chest, batch->output, recipe->data.numConstructed, owner);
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
            NPC::UpdateNPC(npc->As<RE::Actor>(), furniture.get());
        }
    });
    return RE::BSEventNotifyControl::kContinue;
}
