#pragma once
#include <map>
#include <shared_mutex>
#include <unordered_set>

#include "AoTAPI.h"
#include "Config.h"
#include "ContainerizeAPI.h"
namespace Cooking {
    struct Ingredient {
        RE::TESBoundObject* item{};
        std::int32_t count{};
    };
    struct Job {
        RE::FormID fake{};
        RE::ObjectRefHandle station;
        RE::ObjectRefHandle chest;
        std::vector<Ingredient> ingredients;
    };
    struct CraftContext {
        Job job;
        RE::TESBoundObject* output{};
        bool received{};
    };
    std::int32_t CountItems(RE::TESObjectREFR* owner, RE::TESBoundObject* item);
    class Jobs : public RE::BSTEventSink<RE::TESContainerChangedEvent> {
    public:
        static Jobs& Get();
        bool Initialize();
        void OnGameLoaded();
        bool Full(RE::TESObjectREFR* station) const;
        std::optional<Job> Prepare(RE::TESObjectREFR* station);
        void Commit(Job job);
        void Discard(Job job);
        void AddIngredient(Job& job, RE::TESBoundObject* item, std::int32_t count);
        std::wstring Describe(RE::FormID fake) const;
        void Save(SKSE::SerializationInterface* serialization);
        void Load(SKSE::SerializationInterface* serialization);
        void Reset();
        RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* event,
                                              RE::BSTEventSource<RE::TESContainerChangedEvent>*) override;
        const ContainerizeAPI::Interface* Storage() const { return storage; }
        const AoTAPI::Interface* Time() const { return time; }
        bool Active() const { return active.load(); }

    private:
        RE::TESBoundObject* FindCurrentBatch(const Job& job) const;
        void Settle(RE::FormID fake, bool cancelled);
        void QueueSettlement(RE::FormID fake, bool cancelled);
        const ContainerizeAPI::Interface* storage{};
        const AoTAPI::Interface* time{};
        std::map<RE::FormID, Job> jobs;
        std::unordered_set<RE::FormID> settling;
        mutable std::shared_mutex mutex;
        std::atomic_bool active{};
    };
}
