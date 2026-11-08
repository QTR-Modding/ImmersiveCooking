#pragma once
#include <shared_mutex>
#include "AlchemyOfTime/API.h"
#include "Config.h"
#include "Containerize/API.h"
#include <REX/REX/Singleton.h>

namespace Cooking {
    struct CraftContext {
        RE::FormID fake{};
        RE::ObjectRefHandle ingredientsChest;
        RE::TESBoundObject* output{};
        bool received{};
    };

    constexpr auto titleColor = L"#E9954A";
    constexpr auto rowColor = L"#FFCC80";
    constexpr auto separatorColor = L"#9AA0A6";
    std::wstring FormatTime(float hours);
    std::int32_t CountItems(RE::TESObjectREFR* owner, RE::TESBoundObject* item);

    std::size_t CountBatches(const RE::TESObjectREFR* station);
    bool IsFull(RE::TESObjectREFR* station);
    bool IsBatchItem(const RE::TESBoundObject* item);
    bool IsIngredientContainer(const RE::TESBoundObject* item);
    RE::TESBoundObject* FindIngredients(RE::TESObjectREFR* chest);
    bool RemoveIngredientContainer(RE::TESObjectREFR* chest, RE::TESBoundObject* item, bool consume);

    class Manager : public REX::Singleton<Manager>,
                    public RE::BSTEventSink<RE::TESContainerChangedEvent> {
    public:
        bool Initialize();
        void OnGameLoaded();
        std::optional<CraftContext> Prepare(const RE::TESObjectREFR* station) const;
        void UpdateModel(RE::FormID chestID) const;
        void Discard(RE::FormID fake) const;
        void Reset();
        RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* event,
                                              RE::BSTEventSource<RE::TESContainerChangedEvent>*) override;
        const ContainerizeAPI::Interface* Storage() const { return storage; }
        std::wstring BuildLore(RE::FormID fake) const;

    private:
        bool DeRegisterBatch(RE::FormID fake, RE::TESObjectREFR* chest) const;
        void Settle(RE::FormID fake, bool cancelled);
        void QueueSettlement(RE::FormID fake, bool cancelled);
        const ContainerizeAPI::Interface* storage{};
        const AoT_API::Interface* aot{};
        std::unordered_set<RE::FormID> settling;
        mutable std::shared_mutex mutex;
    };
}