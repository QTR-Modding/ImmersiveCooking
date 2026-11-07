#pragma once
#include <map>
#include <shared_mutex>
#include <unordered_set>

#include "AlchemyOfTime/API.h"
#include "Config.h"
#include "Containerize/API.h"

namespace Cooking {
    struct Ingredient {
        RE::TESBoundObject* item{};
        std::int32_t count{};
    };

    struct Job {
        RE::FormID fake{};
        RE::FormID pot{};
        RE::ObjectRefHandle chest;
        std::vector<Ingredient> ingredients;
    };

    struct CraftContext {
        Job job;
        RE::TESBoundObject* output{};
        bool received{};
    };

    constexpr auto titleColor = L"#E9954A";
    constexpr auto rowColor = L"#FFCC80";
    constexpr auto separatorColor = L"#9AA0A6";
    std::wstring FormatTime(float hours);
    std::int32_t CountItems(RE::TESObjectREFR* owner, RE::TESBoundObject* item);

    class Jobs : public RE::BSTEventSink<RE::TESContainerChangedEvent> {
    public:
        static Jobs& Get();
        bool Initialize();
        void OnGameLoaded();
        std::size_t Count(const RE::TESObjectREFR* station) const;
        bool Full(const RE::TESObjectREFR* station, std::uint32_t limit) const;
        std::optional<Job> Prepare(const RE::TESObjectREFR* station);
        void Commit(Job job);
        void Discard(Job job);
        void AddIngredient(Job& job, RE::TESBoundObject* item, std::int32_t count);
        void Save(SKSE::SerializationInterface* serialization);
        void Load(SKSE::SerializationInterface* serialization);
        void Reset();
        RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* event,
                                              RE::BSTEventSource<RE::TESContainerChangedEvent>*) override;
        const ContainerizeAPI::Interface* Storage() const { return storage; }
        std::wstring BuildLore(RE::FormID fake) const;

    private:
        RE::TESBoundObject* FindCurrentBatch(const Job& job) const;
        static void UpdateModel(const Job& job);
        void Settle(RE::FormID fake, bool cancelled);
        void QueueSettlement(RE::FormID fake, bool cancelled);
        const ContainerizeAPI::Interface* storage{};
        const AoT_API::Interface* aot{};
        std::map<RE::FormID, Job> jobs;
        std::unordered_set<RE::FormID> settling;
        mutable std::shared_mutex mutex;
    };
}