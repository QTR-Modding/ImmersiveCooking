#include "Jobs.h"
namespace Cooking {
    std::int32_t CountItems(RE::TESObjectREFR* owner, RE::TESBoundObject* item) {
        const auto counts =
            owner->GetInventoryCounts([item](RE::TESBoundObject& candidate) { return &candidate == item; });
        const auto found = counts.find(item);
        return found == counts.end() ? 0 : found->second;
    }
    Jobs& Jobs::Get() {
        static Jobs value;
        return value;
    }
    bool Jobs::Initialize() {
        aot = AoT_API::RequestAPI();
        if (!aot) logger::warn("AoT progress API is unavailable; cooking times will not be displayed.");
        storage = ContainerizeAPI::RequestAPI();
        if (!storage) logger::error("Containerize lifecycle API is required.");
        return storage != nullptr;
    }
    std::size_t Jobs::Count(RE::TESObjectREFR* station) const {
        const auto pot = storage->GetChest(station->GetFormID());
        std::shared_lock lock(mutex);
        return std::ranges::count_if(jobs, [&](const auto& entry) {
                   return entry.second.pot == pot;
               });
    }
    bool Jobs::Full(RE::TESObjectREFR* station, std::uint32_t limit) const {
        return Count(station) >= limit;
    }
    std::optional<Job> Jobs::Prepare(RE::TESObjectREFR* station) {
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
        return Job{fake, pot->GetFormID(), chest->CreateRefHandle(), {}};
    }
    void Jobs::UpdateModel(const Job& job) {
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
    void Jobs::Commit(Job job) {
        UpdateModel(job);
        const auto fake = job.fake;
        std::unique_lock lock(mutex);
        jobs.emplace(fake, std::move(job));
    }
    void Jobs::Discard(Job job) {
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
    void Jobs::AddIngredient(Job& job, RE::TESBoundObject* item, std::int32_t count) {
        if (count <= 0) return;
        const auto found = std::ranges::find(job.ingredients, item, &Ingredient::item);
        if (found == job.ingredients.end())
            job.ingredients.push_back({item, count});
        else
            found->count += count;
    }
    void Jobs::QueueSettlement(RE::FormID fake, bool cancelled) {
        {
            std::unique_lock lock(mutex);
            if (!jobs.contains(fake) || !settling.insert(fake).second) return;
        }
        SKSE::GetTaskInterface()->AddTask([fake, cancelled] { Get().Settle(fake, cancelled); });
    }
    void Jobs::Settle(RE::FormID fake, bool cancelled) {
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
    RE::BSEventNotifyControl Jobs::ProcessEvent(const RE::TESContainerChangedEvent* event,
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
    RE::TESBoundObject* Jobs::FindCurrentBatch(const Job& job) const {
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
    void Jobs::OnGameLoaded() {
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
    void Jobs::Reset() {
        std::unique_lock lock(mutex);
        jobs.clear();
        settling.clear();
    }
}
