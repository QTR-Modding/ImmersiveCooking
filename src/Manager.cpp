#include "Manager.h"
#include "NPC.h"
#include "Portable.h"
#include "PortableAnimation.h"
#include "Serialization.h"

std::int32_t Cooking::CountItems(RE::TESObjectREFR* owner, RE::TESBoundObject* item) {
    if (const auto changes = owner->GetInventoryChanges())
        return changes->GetItemCount(item);
    return 0;
}

bool Cooking::Manager::Initialize() {
    aot = AoT_API::RequestAPI();
    if (!aot) logger::warn("AoT progress API is unavailable; cooking times will not be displayed.");
    storage = ContainerizeAPI::RequestAPI();
    if (!storage) logger::error("Containerize lifecycle API is required.");
    return storage != nullptr;
}

std::size_t Cooking::CountBatches(const RE::TESObjectREFR* station) {
    const auto chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(
        Manager::GetSingleton()->Storage()->GetChest(station->GetFormID()));
    if (!chest) return 0;
    const auto changes = chest->GetInventoryChanges(true);
    if (!changes || !changes->entryList) return 0;
    std::size_t count = 0;
    for (const auto entry : *changes->entryList) {
        if (!entry || !entry->object || entry->countDelta <= 0) continue;
        if (IsBatchItem(entry->object)) count += entry->countDelta;
    }
    return count;
}

bool Cooking::IsFull(RE::TESObjectREFR* station, const std::uint32_t limit) {
    return limit && config.timedCooking.enabled.load() && CountBatches(station) >= limit;
}

bool Cooking::HasPlayableContents(RE::TESObjectREFR* chest) {
    const auto changes = chest->GetInventoryChanges(true);
    return changes && changes->entryList && std::ranges::any_of(*changes->entryList, [](const auto entry) {
        return entry && entry->object && entry->countDelta > 0 && entry->object->GetPlayable();
    });
}

bool Cooking::IsBatchItem(const RE::TESBoundObject* item) {
    const auto batch = item->As<RE::TESObjectMISC>();
    return batch && batch->HasKeyword(config.loreKeyword);
}

bool Cooking::IsBatchOutput(const RE::TESBoundObject* item) {
    return item != config.batch && item != config.timer && item != config.ready && item != config.cooling &&
           !IsIngredientContainer(item);
}

bool Cooking::IsIngredientContainer(const RE::TESBoundObject* item) {
    if (!item->Is(RE::FormType::Misc)) return false;
    const auto storage = Manager::GetSingleton()->Storage();
    return storage->GetRealID(storage->GetChest(item->GetFormID())) == config.ingredients->GetFormID();
}

RE::TESBoundObject* Cooking::FindIngredients(RE::TESObjectREFR* chest) {
    const auto changes = chest->GetInventoryChanges(true);
    if (!changes || !changes->entryList) return nullptr;
    for (const auto entry : *changes->entryList)
        if (entry && entry->object && entry->countDelta > 0 && entry->object != config.ingredients &&
            IsIngredientContainer(entry->object))
            return entry->object;
    return nullptr;
}

RE::TESBoundObject* Cooking::Manager::SelectIngredient(RE::TESObjectREFR* ingredients) {
    const auto changes = ingredients->GetInventoryChanges(true);
    if (!changes || !changes->entryList) {
        return nullptr;
    }
    const auto priority = [](const RE::TESBoundObject* item) {
        return std::pair{!item->Is(RE::FormType::AlchemyItem), item->GetFormID()};
    };
    RE::TESBoundObject* selected = nullptr;
    for (const auto entry : *changes->entryList) {
        const auto item = entry ? entry->object : nullptr;
        if (item && entry->countDelta > 0 && item->GetPlayable() &&
            (!selected || priority(item) < priority(selected))) {
            selected = item;
        }
    }
    return selected;
}

bool Cooking::RemoveIngredientContainer(RE::TESObjectREFR* chest, RE::TESBoundObject* item, const bool consume,
                                        RE::TESObjectREFR* animationStation) {
    if (!item) return true;
    const auto storage = Manager::GetSingleton()->Storage();
    const auto ingredients = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetChest(item->GetFormID()));
    if (!ingredients) {
        return false;
    }
    const auto ingredient = animationStation ? Manager::SelectIngredient(ingredients) : nullptr;
    if (consume) {
        for (const auto& [object, entry] : ingredients->GetInventory())
            if (entry.first > 0 && object != config.ingredients)
                ingredients->RemoveItem(object, entry.first, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
    } else {
        const auto player = RE::PlayerCharacter::GetSingleton();
        chest->RemoveItem(item, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, player);
        chest = player;
    }
    if (!storage->DeRegister(item->GetFormID())) return false;
    chest->RemoveItem(config.ingredients, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
    if (ingredient) {
        PortableAnimation::PlayTake(animationStation, ingredient);
    }
    return true;
}

std::optional<Cooking::CraftContext> Cooking::Manager::Prepare(const RE::TESObjectREFR* station,
                                                               const RE::BGSConstructibleObject* recipe,
                                                               RE::TESForm* owner) {
    if (!storage->Initialize(station->GetFormID(), 0, nullptr)) return std::nullopt;
    const auto pot = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetChest(station->GetFormID()));
    if (!pot) return std::nullopt;
    const auto extra = owner ? RE::ExtraDataList::Create() : nullptr;
    if (extra) {
        extra->SetOwner(owner);
    } else if (owner) {
        logger::warn("Could not create ownership data for cooking batch at {:08X}.", station->GetFormID());
    }
    pot->AddObjectToContainer(config.batch, extra, 1, nullptr);
    const auto fake = storage->Initialize(config.batch->GetFormID(), pot->GetFormID(), nullptr);
    if (!fake) {
        pot->RemoveItem(config.batch, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
        return std::nullopt;
    }
    const auto chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetChest(fake));
    if (!chest) {
        logger::error("Initialized cooking batch has no storage.");
        return std::nullopt;
    }
    const auto ingredientsFake = storage->Initialize(config.ingredients->GetFormID(), chest->GetFormID(), nullptr);
    const auto ingredientsChest = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetChest(ingredientsFake));
    if (!ingredientsChest) {
        Discard(fake);
        return std::nullopt;
    }
    SetSpeed(RE::TESForm::LookupByID<RE::TESObjectMISC>(ingredientsFake), recipe);
    {
        std::unique_lock lock(mutex);
        batchRecipes[chest->GetFormID()] = recipe->GetFormID();
    }
    if (station->GetBaseObject()->Is(RE::FormType::Misc) &&
        !Portable::GetSingleton()->HasHeat(station)) {
        chest->AddObjectToContainer(config.cooling, nullptr, 1, nullptr);
    }
    if (owner) {
        chest->SetOwner(owner);
        ingredientsChest->SetOwner(owner);
    }
    return CraftContext{
        .fake = fake,
        .batchChest = chest->CreateRefHandle(),
        .ingredientsChest = ingredientsChest->CreateRefHandle(),
        .output = recipe->createdItem->As<RE::TESBoundObject>()
    };
}

void Cooking::Manager::RefreshBatch(const CraftContext& batch) const {
    const auto ingredientsChest = batch.ingredientsChest.get();
    storage->Rename(batch.fake, config.translations.Format(batchNameKey, batch.output->GetName()).c_str());
    storage->Refresh(ingredientsChest->GetFormID());
    UpdateModel(batch.fake, batch.output);
}

bool Cooking::Manager::UpdateModel(const RE::FormID batchID, RE::TESBoundObject* food) {
    const auto model = food->As<RE::TESModelTextureSwap>();
    if (!model) {
        return false;
    }
    const auto batch = RE::TESForm::LookupByID<RE::TESObjectMISC>(batchID);
    if (!batch) {
        logger::error("Cooking batch {:08X} has no item.", batchID);
        return false;
    }
    batch->As<RE::TESModelTextureSwap>()->CopyComponent(model);
    return true;
}

bool Cooking::Manager::DeRegisterBatch(const RE::FormID fake, RE::TESObjectREFR* chest) {
    const auto chestID = chest->GetFormID();
    chest->RemoveItem(config.batch, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
    if (storage->DeRegister(fake)) {
        std::unique_lock lock(mutex);
        batchRecipes.erase(chestID);
        return true;
    }
    if (storage->GetChest(fake) == chest->GetFormID())
        chest->AddObjectToContainer(config.batch, nullptr, 1, nullptr);
    return false;
}

void Cooking::Manager::Discard(const RE::FormID fake) {
    const auto chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetChest(fake));
    if (!chest) return;
    if (!RemoveIngredientContainer(chest, FindIngredients(chest), true)) {
        logger::error("Unused cooking ingredients could not be deregistered.");
        return;
    }
    for (const auto& [item, entry] : chest->GetInventory())
        if (entry.first > 0 && item != config.batch)
            chest->RemoveItem(item, entry.first, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
    if (!DeRegisterBatch(fake, chest))
        logger::error("Unused cooking batch {:08X} could not be deregistered.", fake);
}

void Cooking::Manager::QueueSettlement(RE::FormID fake, const std::optional<RE::FormID> takeSource) {
    {
        std::unique_lock lock(mutex);
        const auto [pending, inserted] = settling.try_emplace(fake, takeSource);
        if (!inserted) {
            if (takeSource) {
                pending->second = takeSource;
            }
            return;
        }
    }
    SKSE::GetTaskInterface()->AddTask([fake] { GetSingleton()->Settle(fake); });
}

void Cooking::Manager::Settle(RE::FormID fake) {
    std::optional<RE::FormID> takeSource;
    {
        std::shared_lock lock(mutex);
        const auto pending = settling.find(fake);
        if (pending == settling.end()) {
            return;
        }
        takeSource = pending->second;
    }
    const SKSE::stl::scope_exit cleanup{[this, fake] {
        std::unique_lock lock(mutex);
        settling.erase(fake);
    }};
    const auto chestID = storage->GetChest(fake);
    const auto batch_chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(chestID);
    if (!batch_chest) {
        logger::error("Cooking storage {:08X} is unavailable.", fake);
        return;
    }
    const auto player = RE::PlayerCharacter::GetSingleton();
    bool cancelled = takeSource.has_value();
    if (!cancelled) {
        const auto item = RE::TESForm::LookupByID<RE::TESBoundObject>(fake);
        cancelled = item && CountItems(player, item) > 0;
    }
    if (!cancelled && CountItems(batch_chest, config.ready) <= 0) return;
    const auto animationStation = takeSource && PortableAnimation::Available()
                                      ? FindStationForChest(*takeSource)
                                      : nullptr;
    if (!RemoveIngredientContainer(batch_chest, FindIngredients(batch_chest), !cancelled, animationStation)) {
        logger::error("Cooking ingredients for batch {:08X} could not be deregistered.", fake);
        return;
    }
    for (const auto& [item, entry] : batch_chest->GetInventory()) {
        if (entry.first > 0 && item != config.batch && (cancelled || item == config.timer || item == config.cooling)) {
            batch_chest->RemoveItem(item, entry.first, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
        }
    }
    if (!DeRegisterBatch(fake, batch_chest)) {
        logger::error("Cooking batch {:08X} could not be deregistered.", fake);
    }
}

RE::TESObjectREFR* Cooking::Manager::GetLinkedReference(const RE::FormID chestID) const {
    const auto a_linkedFormID = storage->GetLinkedForm(chestID);
    return a_linkedFormID ? RE::TESForm::LookupByID<RE::TESObjectREFR>(a_linkedFormID) : nullptr;
}

RE::TESObjectREFR* Cooking::Manager::FindCookingStationForChest(const RE::TESObjectREFR* chest) const {
    const auto station = GetLinkedReference(chest->GetFormID());
    const auto furniture = station ? station->GetBaseObject()->As<RE::TESFurniture>() : nullptr;
    return furniture && config.GetStationSettings(furniture) ? station : nullptr;
}

RE::TESObjectREFR* Cooking::Manager::FindStationForChest(const RE::FormID chestID) const {
    const auto station = chestID ? GetLinkedReference(chestID) : nullptr;
    const auto base = station ? station->GetBaseObject() : nullptr;
    return base && config.GetStationSettings(base) ? station : nullptr;
}

void Cooking::Manager::FinishReadyTransfer(RE::TESObjectREFR* destination, const std::int32_t count) const {
    destination->RemoveItem(config.ready, count, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
    const auto station = GetLinkedReference(destination->GetFormID());
    if (station) {
        if (const auto a_actor = NPC::FindUser(station)) {
            NPC::UpdateNPC(a_actor.get(), station, NPC::CookingTrigger::BatchFinished);
        }
    }
}

RE::BSEventNotifyControl Cooking::Manager::ProcessEvent(const RE::TESContainerChangedEvent* event,
                                                        RE::BSTEventSource<RE::TESContainerChangedEvent>*) {
    if (!event) {
        return RE::BSEventNotifyControl::kContinue;
    }
    const auto item = RE::TESForm::LookupByID<RE::TESBoundObject>(event->baseObj);
    if (item && item->GetPlayable()) {
        const auto portable = Portable::GetSingleton();
        portable->UpdateCookingLink(event->oldContainer);
        portable->UpdateCookingLink(event->newContainer);
    }
    if (!event->newContainer) return RE::BSEventNotifyControl::kContinue;
    if (event->baseObj == config.ready->GetFormID()) {
        const auto linked = storage->GetLinkedForm(event->newContainer);
        const auto batch = RE::TESForm::LookupByID<RE::TESBoundObject>(linked);
        if (batch && IsBatchItem(batch)) {
            QueueSettlement(linked);
        } else if (const auto destination = RE::TESForm::LookupByID<RE::TESObjectREFR>(event->newContainer)) {
            const auto handle = destination->CreateRefHandle();
            const auto count = event->itemCount;
            SKSE::GetTaskInterface()->AddTask([handle, count] {
                if (const auto destination = handle.get()) {
                    GetSingleton()->FinishReadyTransfer(destination.get(), count);
                }
            });
        }
    } else if (event->newContainer == player_refid && item) {
        if (IsBatchItem(item)) {
            QueueSettlement(event->baseObj, event->oldContainer);
        } else if (event->itemCount > 0 && item->GetPlayable() && PortableAnimation::Available()) {
            if (const auto station = FindStationForChest(event->oldContainer); station &&
                                                                               std::ranges::any_of(
                                                                                   config.recipes,
                                                                                   [item](const auto& recipe) {
                                                                                       return recipe.first->createdItem
                                                                                           == item;
                                                                                   })) {
                PortableAnimation::PlayTake(station, item);
            }
        }
    }
    return RE::BSEventNotifyControl::kContinue;
}

RE::BSEventNotifyControl Cooking::Manager::ProcessEvent(const RE::TESFurnitureEvent* event,
                                                        RE::BSTEventSource<RE::TESFurnitureEvent>*) {
    if (!event || event->type != RE::TESFurnitureEvent::FurnitureEventType::kEnter ||
        !event->actor || event->actor->IsPlayerRef() || !event->targetFurniture ||
        !config.GetStationSettings(event->targetFurniture->GetBaseObject())) {
        return RE::BSEventNotifyControl::kContinue;
    }
    const auto actor = event->actor->CreateRefHandle();
    const auto station = event->targetFurniture->CreateRefHandle();
    SKSE::GetTaskInterface()->AddTask([actor, station] {
        const auto a_actorRef = actor.get();
        const auto furniture = station.get();
        if (const auto a_npc = a_actorRef ? a_actorRef->As<RE::Actor>() : nullptr;
            a_npc && furniture && a_npc->GetOccupiedFurniture() == station) {
            NPC::UpdateNPC(a_npc, furniture.get(), NPC::CookingTrigger::FurnitureEnter);
        }
    });
    return RE::BSEventNotifyControl::kContinue;
}

void Cooking::Manager::OnGameLoaded() {
    std::vector<RE::FormID> chests(storage->GetChests(config.batch->GetFormID(), {}));
    storage->GetChests(config.batch->GetFormID(), chests);
    for (const auto chestID : chests) {
        const auto chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(chestID);
        if (!chest) {
            logger::error("Cooking batch storage {:08X} is unavailable.", chestID);
            continue;
        }
        RE::FormID recipeID{};
        {
            std::shared_lock lock(mutex);
            if (const auto found = batchRecipes.find(chestID); found != batchRecipes.end()) {
                recipeID = found->second;
            }
        }
        if (const auto recipe = RE::TESForm::LookupByID<RE::BGSConstructibleObject>(recipeID)) {
            SetSpeed(FindIngredients(chest), recipe);
        }
        const auto a_changes = chest->GetInventoryChanges(true);
        if (!a_changes || !a_changes->entryList) {
            continue;
        }
        const auto batchID = storage->GetLinkedForm(chestID);
        for (const auto entry : *a_changes->entryList) {
            if (entry && entry->object && entry->countDelta > 0 &&
                IsBatchOutput(entry->object) && UpdateModel(batchID, entry->object)) {
                break;
            }
        }
    }
}

void Cooking::Manager::Reset() {
    std::unique_lock lock(mutex);
    settling.clear();
    batchRecipes.clear();
}

void Cooking::Manager::SetSpeed(RE::TESBoundObject* ingredients, const RE::BGSConstructibleObject* recipe) {
    const auto configured = config.recipes.find(recipe);
    if (!ingredients || configured == config.recipes.end()) {
        return;
    }
    const auto keywords = ingredients->As<RE::BGSKeywordForm>();
    for (auto remaining = keywords->GetNumKeywords(); remaining > 0; --remaining) {
        const auto index = remaining - 1;
        const auto keyword = keywords->GetKeywords()[index];
        if (keyword != configured->second && config.speedKeywords.contains(keyword)) {
            keywords->RemoveKeyword(index);
        }
    }
    keywords->AddKeyword(configured->second);
}

bool Cooking::Manager::RegisterSerialization() {
    using ::Serialization::V2::Type;
    return records.Register(Serialization::batchRecord, Serialization::version, batchRecipes, Type::FormID,
                            Type::FormID);
}

void Cooking::Manager::Save(const SKSE::SerializationInterface* serialization) const {
    std::shared_lock lock(mutex);
    if (!records.Save(serialization)) {
        logger::error("Could not save cooking recipes.");
    }
}

void Cooking::Manager::Load(const SKSE::SerializationInterface* serialization) const {
    std::unique_lock lock(mutex);
    if (!records.Load(serialization)) {
        logger::error("Could not load cooking recipes.");
    }
}