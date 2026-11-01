#include "Hooks.h"
#include "Jobs.h"
#include "Serialization.h"
#include "logger.h"
namespace {
    bool configured{};
    void OnMessage(SKSE::MessagingInterface::Message* message) {
        if (message->type == SKSE::MessagingInterface::kPostLoad) {
            Cooking::config.GeneratePreset();
        } else if (message->type == SKSE::MessagingInterface::kDataLoaded) {
            if (!Cooking::config.Load()) {
                logger::error("CookingTakesTime.esp or configured foods could not be loaded.");
                return;
            }
            configured = Cooking::Hooks::Install();
            if (configured) RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink(&Cooking::Jobs::Get());
        } else if (message->type == SKSE::MessagingInterface::kPostLoadGame ||
                   message->type == SKSE::MessagingInterface::kNewGame) {
            if (configured) Cooking::Jobs::Get().OnGameLoaded();
        }
    }
}
SKSEPluginLoad(const SKSE::LoadInterface* skse) {
    SKSE::Init(skse);
    SetupLog();
    Cooking::Serialization::Install();
    return SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
}
