#include "Manager.h"

std::int32_t Cooking::CountItems(RE::TESObjectREFR* owner, RE::TESBoundObject* item) {
    const auto counts =
        owner->GetInventoryCounts([item](const RE::TESBoundObject& candidate) { return &candidate == item; });
    const auto found = counts.find(item);
    return found == counts.end() ? 0 : found->second;
}

Cooking::Manager& Cooking::Manager::Get() {
    static Manager value;
    return value;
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
        Manager::Get().Storage()->GetChest(station->GetFormID()));
    if (!chest) return 0;
    const auto changes = chest->GetInventoryChanges(true);
    if (!changes || !changes->entryList) return 0;
    std::size_t count = 0;
    for (const auto entry : *changes->entryList) {
        if (!entry || !entry->object || entry->countDelta <= 0) continue;
        const auto batch = entry->object->As<RE::TESObjectMISC>();
        if (batch && batch->HasKeyword(config.loreKeyword)) count += entry->countDelta;
    }
    return count;
}

bool Cooking::IsFull(RE::TESObjectREFR* station) {
    const auto limit = config.GetStationLimit(station->GetBaseObject()->As<RE::TESFurniture>());
    return limit && CountBatches(station) >= limit;
}

std::optional<Cooking::Job> Cooking::Manager::Prepare(const RE::TESObjectREFR* station) const {
    if (!storage->Initialize(station->GetFormID(), 0, nullptr)) return std::nullopt;
    const auto pot = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetChest(station->GetFormID()));
    if (!pot) return std::nullopt;
    pot->AddObjectToContainer(config.batch, nullptr, 1, nullptr);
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
    return Job{.fake = fake, .pot = pot->GetFormID(), .chest = chest->CreateRefHandle(), .ingredients = {}};
}

void Cooking::Manager::UpdateModel(const Job& job) {
    const auto chest = job.chest.get();
    const auto batch = RE::TESForm::LookupByID<RE::TESObjectMISC>(job.fake);
    batch->AddKeyword(config.loreKeyword);
    for (const auto& [item, count] : chest->GetInventoryCounts()) {
        if (count <= 0 || item == config.batch || item == config.timer || item == config.ready) continue;
        if (const auto model = item->As<RE::TESModelTextureSwap>()) {
            batch->As<RE::TESModelTextureSwap>()->CopyComponent(model);
            return;
        }
    }
}

void Cooking::Manager::Commit(Job job) {
    UpdateModel(job);
    const auto fake = job.fake;
    std::unique_lock lock(mutex);
    jobs.emplace(fake, std::move(job));
}

void Cooking::Manager::Discard(Job job) const {
    const auto chest = job.chest.get();
    if (!chest) return;
    for (const auto& [item, entry] : chest->GetInventory())
        if (entry.first > 0 && item != config.batch)
            chest->RemoveItem(item, entry.first, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
    const auto pot = RE::TESForm::LookupByID<RE::TESObjectREFR>(job.pot);
    if (storage->DeRegister(job.fake)) {
        if (pot) pot->RemoveItem(config.batch, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
    } else
        logger::error("Unused cooking batch {:08X} could not be deregistered.", job.fake);
}

void Cooking::Manager::AddIngredient(Job& job, RE::TESBoundObject* item, const std::int32_t count) {
    if (count <= 0) return;
    const auto found = std::ranges::find(job.ingredients, item, &Ingredient::item);
    if (found == job.ingredients.end())
        job.ingredients.push_back({.item = item, .count = count});
    else
        found->count += count;
}

void Cooking::Manager::QueueSettlement(RE::FormID fake, bool cancelled) {
    {
        std::unique_lock lock(mutex);
        if (!jobs.contains(fake) || !settling.insert(fake).second) return;
    }
    SKSE::GetTaskInterface()->AddTask([fake, cancelled] { Get().Settle(fake, cancelled); });
}

void Cooking::Manager::Settle(RE::FormID fake, bool cancelled) {
    Job job;
    {
        std::shared_lock lock(mutex);
        if (!jobs.contains(fake)) return;
        job = jobs.at(fake);
    }
    const auto chest = job.chest.get();
    if (!chest) {
        logger::error("Cooking storage {:08X} is unavailable.", fake);
        return;
    }
    const auto player = RE::PlayerCharacter::GetSingleton();
    if (!cancelled) {
        const auto item = RE::TESForm::LookupByID<RE::TESBoundObject>(fake);
        cancelled = item && CountItems(player, item) > 0;
    }
    auto destination = cancelled
                           ? player
                           : RE::TESForm::LookupByID<RE::TESObjectREFR>(job.pot);
    if (!destination) destination = player;
    const auto ready_count = cancelled ? 0 : CountItems(chest.get(), config.ready);
    if (!cancelled && ready_count <= 0) {
        std::unique_lock lock(mutex);
        settling.erase(fake);
        return;
    }
    for (const auto& [item, entry] : chest->GetInventory()) {
        if (entry.first > 0 && item != config.batch && (cancelled || item == config.timer || item == config.ready))
            chest->RemoveItem(item, entry.first, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
    }
    if (!storage->DeRegister(fake)) {
        if (ready_count > 0) chest->AddObjectToContainer(config.ready, nullptr, ready_count, nullptr);
        logger::error("Cooking batch {:08X} could not be deregistered; its job is retained.", fake);
        std::unique_lock lock(mutex);
        settling.erase(fake);
        return;
    }
    destination->RemoveItem(config.batch, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
    if (cancelled)
        for (const auto& ingredient : job.ingredients)
            player->AddObjectToContainer(ingredient.item, nullptr, ingredient.count, nullptr);
    {
        std::unique_lock lock(mutex);
        jobs.erase(fake);
        settling.erase(fake);
    }
    if (!storage->Refresh(job.pot)) logger::warn("Cooking station {:08X} could not be refreshed.", job.pot);
}

RE::BSEventNotifyControl Cooking::Manager::ProcessEvent(const RE::TESContainerChangedEvent* event,
                                                     RE::BSTEventSource<RE::TESContainerChangedEvent>*) {
    if (!event) return RE::BSEventNotifyControl::kContinue;
    if (event->baseObj == config.ready->GetFormID() && event->newContainer) {
        std::vector<RE::FormID> finished;
        {
            std::shared_lock lock(mutex);
            for (const auto& [fake, job] : jobs) {
                const auto chest = job.chest.get();
                if (chest && chest->GetFormID() == event->newContainer) finished.push_back(fake);
            }
        }
        for (const auto fake : finished) QueueSettlement(fake, false);
    } else if (event->newContainer == RE::PlayerCharacter::GetSingleton()->GetFormID()) {
        QueueSettlement(event->baseObj, true);
    }
    return RE::BSEventNotifyControl::kContinue;
}

RE::TESBoundObject* Cooking::Manager::FindCurrentBatch(const Job& job) const {
    const auto chest = job.chest.get();
    if (!chest) return nullptr;
    const auto pot = RE::TESForm::LookupByID<RE::TESObjectREFR>(job.pot);
    for (const auto owner : {pot, static_cast<RE::TESObjectREFR*>(RE::PlayerCharacter::GetSingleton())}) {
        if (!owner) continue;
        for (const auto& [item, count] : owner->GetInventoryCounts())
            if (count > 0 && storage->GetChest(item->GetFormID()) == chest->GetFormID()) return item;
    }
    return nullptr;
}

void Cooking::Manager::OnGameLoaded() {
    std::vector<RE::FormID> completed, cancelled;
    const auto player = RE::PlayerCharacter::GetSingleton();
    std::unique_lock lock(mutex);
    auto savedJobs = std::exchange(jobs, {});
    for (auto& [savedFake, job] : savedJobs) {
        const auto item = FindCurrentBatch(job);
        if (!item) {
            logger::error("Saved cooking batch {:08X} could not be found in its pot or player inventory.",
                          savedFake);
            jobs.emplace(savedFake, std::move(job));
            continue;
        }
        job.fake = item->GetFormID();
        UpdateModel(job);
        if (CountItems(player, item) > 0)
            cancelled.push_back(job.fake);
        else if (CountItems(job.chest.get().get(), config.ready) > 0)
            completed.push_back(job.fake);
        jobs.emplace(job.fake, std::move(job));
    }
    lock.unlock();
    for (const auto fake : cancelled) QueueSettlement(fake, true);
    for (const auto fake : completed) QueueSettlement(fake, false);
}

void Cooking::Manager::Reset() {
    std::unique_lock lock(mutex);
    jobs.clear();
    settling.clear();
}