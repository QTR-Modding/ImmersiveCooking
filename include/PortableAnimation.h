#pragma once
#include <REX/REX/Singleton.h>

namespace Cooking {
    class PortableAnimation : public REX::Singleton<PortableAnimation>,
                              public RE::BSTEventSink<RE::BSAnimationGraphEvent> {
    public:
        static bool Available();
        void PlayDrop(RE::TESObjectREFR* pot, const RE::TESBoundObject* item);
        void PlayTake(RE::TESObjectREFR* pot, const RE::TESBoundObject* item);
        void PlayPendingTake();
        void UpdateFlight(float a_delta);
        void Reset();
        RE::BSEventNotifyControl ProcessEvent(const RE::BSAnimationGraphEvent* event,
                                              RE::BSTEventSource<RE::BSAnimationGraphEvent>*) override;

    private:
        struct PendingTake {
            RE::ObjectRefHandle pot;
            RE::FormID item;
        };

        struct Flight {
            RE::ObjectRefHandle pot;
            bool taking;
            float duration;
            float arcHeight;
            std::chrono::steady_clock::time_point end;
            std::optional<RE::NiPoint3> origin;
            std::optional<float> elapsed;
        };

        void Play(RE::TESObjectREFR* pot, RE::FormID item, bool taking);
        std::optional<PendingTake> pendingTake;
        std::optional<Flight> flight;
    };
}
