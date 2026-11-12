#include "Hooks.h"
#include "MCP.h"
#include "Manager.h"
#include "Portable.h"
#include "Serialization.h"
#include "CLibUtilsQTR/Logging.hpp"


namespace {
    inline bool configured{};
    // ReSharper disable once CppParameterMayBeConstPtrOrRef
    void OnMessage(SKSE::MessagingInterface::Message* message) {
        if (message->type == SKSE::MessagingInterface::kDataLoaded) {
            if (!Cooking::config.Load()) {
                logger::error("CookingTakesTime.esp or configured recipes could not be loaded.");
                return;
            }
            if (!Cooking::Manager::GetSingleton()->Initialize()) return;
            configured = Cooking::Hooks::Install();
            if (configured) {
                Cooking::MCP::Register();
                Cooking::Portable::GetSingleton()->Initialize();
                const auto events = RE::ScriptEventSourceHolder::GetSingleton();
                events->AddEventSink<RE::TESContainerChangedEvent>(Cooking::Manager::GetSingleton());
                events->AddEventSink<RE::TESFurnitureEvent>(Cooking::Manager::GetSingleton());
            }
        } else if (message->type == SKSE::MessagingInterface::kPreLoadGame) {
            Cooking::Manager::GetSingleton()->Reset();
            Cooking::Portable::GetSingleton()->Reset();
        } else if (message->type == SKSE::MessagingInterface::kPostLoadGame ||
                   message->type == SKSE::MessagingInterface::kNewGame) {
            if (message->type == SKSE::MessagingInterface::kNewGame) {
                Cooking::Manager::GetSingleton()->Reset();
                Cooking::Portable::GetSingleton()->Reset();
            }
            if (configured) Cooking::Manager::GetSingleton()->OnGameLoaded();
        }
    }
}


SKSEPluginLoad(const SKSE::LoadInterface* skse) {
    SKSE::Init(skse, false);
    clib_utilsQTR::SetupLog();
    Cooking::Serialization::Initialize();
    return SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
}