#pragma once
#include <shared_mutex>
#include <CLibUtilsQTR/Serialization.hpp>
#include "AlchemyOfTime/API.h"
#include "Config.h"
#include "Containerize/API.h"
#include <REX/REX/Singleton.h>

namespace Cooking {
    struct CraftContext {
        RE::FormID fake{};
        RE::ObjectRefHandle batchChest;
        RE::ObjectRefHandle ingredientsChest;
        RE::TESBoundObject* output{};
        bool received{};
    };

    std::wstring FormatTime(float hours);
    std::int32_t CountItems(RE::TESObjectREFR* owner, RE::TESBoundObject* item);

    std::size_t CountBatches(const RE::TESObjectREFR* station);
    bool IsFull(RE::TESObjectREFR* station, std::uint32_t limit);
    bool HasPlayableContents(RE::TESObjectREFR* chest);
    bool IsBatchItem(const RE::TESBoundObject* item);
    bool IsBatchOutput(const RE::TESBoundObject* item);
    bool IsIngredientContainer(const RE::TESBoundObject* item);
    RE::TESBoundObject* FindIngredients(RE::TESObjectREFR* chest);
    bool RemoveIngredientContainer(RE::TESObjectREFR* chest, RE::TESBoundObject* item, bool consume,
                                   RE::TESObjectREFR* animationStation = nullptr);

    class Manager : public REX::Singleton<Manager>,
                    public RE::BSTEventSink<RE::TESContainerChangedEvent>,
                    public RE::BSTEventSink<RE::TESFurnitureEvent> {
    public:
        bool Initialize();
        static RE::TESBoundObject* SelectIngredient(RE::TESObjectREFR* ingredients);
        void OnGameLoaded();
        std::optional<CraftContext> Prepare(const RE::TESObjectREFR* station,
                                            const RE::BGSConstructibleObject* recipe, RE::TESForm* owner = nullptr);
        void RefreshBatch(const CraftContext& batch) const;
        void Discard(RE::FormID fake);
        bool RegisterSerialization();
        void Save(const SKSE::SerializationInterface* serialization) const;
        void Load(const SKSE::SerializationInterface* serialization) const;
        void Reset();
        RE::BSEventNotifyControl ProcessEvent(const RE::TESContainerChangedEvent* event,
                                              RE::BSTEventSource<RE::TESContainerChangedEvent>*) override;
        RE::BSEventNotifyControl ProcessEvent(const RE::TESFurnitureEvent* event,
                                              RE::BSTEventSource<RE::TESFurnitureEvent>*) override;
        const ContainerizeAPI::Interface* Storage() const { return storage; }
        RE::TESObjectREFR* GetLinkedReference(RE::FormID chestID) const;
        RE::TESObjectREFR* FindCookingStationForChest(const RE::TESObjectREFR* chest) const;
        std::wstring BuildLore(RE::FormID fake) const;

    private:
        static bool UpdateModel(RE::FormID batchID, RE::TESBoundObject* food);
        bool DeRegisterBatch(RE::FormID fake, RE::TESObjectREFR* chest);
        static void SetSpeed(RE::TESBoundObject* ingredients, const RE::BGSConstructibleObject* recipe);
        void Settle(RE::FormID fake);
        void QueueSettlement(RE::FormID fake, std::optional<RE::FormID> takeSource = std::nullopt);
        RE::TESObjectREFR* FindStationForChest(RE::FormID chestID) const;
        void FinishReadyTransfer(RE::TESObjectREFR* destination, std::int32_t count) const;
        const ContainerizeAPI::Interface* storage{};
        const AoT_API::Interface* aot{};
        std::unordered_map<RE::FormID, std::optional<RE::FormID>> settling;
        std::unordered_map<RE::FormID, RE::FormID> batchRecipes;
        // ReSharper disable once CppRedundantQualifier
        ::Serialization::V2::Registry records;
        mutable std::shared_mutex mutex;
    };
}
