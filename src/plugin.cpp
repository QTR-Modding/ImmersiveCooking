#include "Hooks.h"
#include "Manager.h"
#include "Serialization.h"
#include "CLibUtilsQTR/Logging.hpp"


namespace {
    inline bool configured{};
    // ReSharper disable once CppParameterMayBeConstPtrOrRef
    void OnMessage(SKSE::MessagingInterface::Message* message) {
        if (message->type == SKSE::MessagingInterface::kDataLoaded) {
            if (!Cooking::config.Load()) {
                logger::error("CookingTakesTime.esp or configured foods could not be loaded.");
                return;
            }
            if (!Cooking::Manager::GetSingleton()->Initialize()) return;
            configured = Cooking::Hooks::Install();
            if (configured) RE::ScriptEventSourceHolder::GetSingleton()->AddEventSink(Cooking::Manager::GetSingleton());
        } else if (message->type == SKSE::MessagingInterface::kPostLoadGame ||
                   message->type == SKSE::MessagingInterface::kNewGame) {
            if (configured) Cooking::Manager::GetSingleton()->OnGameLoaded();
        }
    }
}


SKSEPluginLoad(const SKSE::LoadInterface* skse) {
    SKSE::Init(skse);
    clib_utilsQTR::SetupLog();
    Cooking::Serialization::Install();
    return SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
}
