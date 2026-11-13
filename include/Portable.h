#pragma once
#include "SkyPrompt/API.hpp"
#include "AlchemyOfTime/API.h"
#include <REX/REX/Singleton.h>

namespace Cooking {
    class Portable : public REX::Singleton<Portable>,
                     public SkyPromptAPI::PromptSink,
                     public RE::BSTEventSink<SKSE::CrosshairRefEvent>,
                     public RE::BSTEventSink<SKSE::ModCallbackEvent>,
                     public RE::BSTEventSink<RE::MenuOpenCloseEvent> {
    public:
        void Initialize();
        void Reset();
        bool HasHeat(const RE::TESObjectREFR* pot) const;
        void UpdateCookingLink(RE::FormID chestID) const;
        RE::TESObjectREFRPtr GetStation(RE::TESObjectREFR* furniture) const;
        void ProcessEvent(SkyPromptAPI::PromptEvent event) const override;
        std::span<const SkyPromptAPI::Prompt> GetPrompts() const override;
        RE::BSEventNotifyControl ProcessEvent(const SKSE::CrosshairRefEvent* event,
                                              RE::BSTEventSource<SKSE::CrosshairRefEvent>*) override;
        RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* event,
                                              RE::BSTEventSource<SKSE::ModCallbackEvent>*) override;
        RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* event,
                                              RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override;

    private:
        static void EnableCookwareModelCloning();
        static bool HasPlayableContents(RE::TESObjectREFR* chest);
        bool CanCook(RE::TESObjectREFR* pot) const;
        void UpdateHeat(RE::TESObjectREFR* pot) const;
        void SetCookingLink(RE::TESObjectREFR* pot, bool cooking) const;
        void UpdatePrompt(RE::TESObjectREFR* pot);
        void Hide();
        void Open(RE::TESObjectREFR* pot);
        void Finish();
        struct Session {
            RE::ObjectRefHandle pot;
            RE::ObjectRefHandle furniture;
        } session;
        SkyPromptAPI::ClientID client{};
        SkyPromptAPI::Prompt prompt{"$IC_Cook", 0, 0, SkyPromptAPI::kHold};
        RE::TESFurniture* menuFurniture{};
        RE::BGSKeyword* cookingKeyword{};
        RE::BGSPerk* hasContentsPerk{};
        RE::BGSPerk* alwaysPerk{};
        const AoT_API::Interface* aot{};
    };
}
