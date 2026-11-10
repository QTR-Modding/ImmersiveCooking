#pragma once

namespace Cooking {
    class Startup final : public RE::BSTEventSink<SKSE::ModCallbackEvent> {
    public:
        void Initialize();
        static void OnMessage(SKSE::MessagingInterface::Message* message);
        RE::BSEventNotifyControl ProcessEvent(const SKSE::ModCallbackEvent* event,
                                              RE::BSTEventSource<SKSE::ModCallbackEvent>*) override;

    private:
        bool configured{};
    };

    inline Startup startup;
}
