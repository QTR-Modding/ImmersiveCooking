#include "Plugin.h"
#include "Hooks.h"
#include "Manager.h"
#include "Portable.h"
#include "Serialization.h"
#include "CLibUtilsQTR/Logging.hpp"

void Cooking::Startup::Initialize() {
    if (!config.Load()) {
        logger::error("CookingTakesTime.esp or configured recipes could not be loaded.");
        return;
    }
    if (!Manager::GetSingleton()->Initialize()) {
        return;
    }
    configured = Hooks::Install();
    if (configured) {
        Portable::GetSingleton()->Initialize();
        const auto events = RE::ScriptEventSourceHolder::GetSingleton();
        events->AddEventSink<RE::TESContainerChangedEvent>(Manager::GetSingleton());
        events->AddEventSink<RE::TESFurnitureEvent>(Manager::GetSingleton());
    }
}

void Cooking::Startup::OnMessage(SKSE::MessagingInterface::Message* message) {
    if (message->type == SKSE::MessagingInterface::kDataLoaded) {
        if (!GetModuleHandleW(L"FormListManipulator.dll")) {
            startup.Initialize();
        }
    } else if (message->type == SKSE::MessagingInterface::kPreLoadGame) {
        Manager::GetSingleton()->Reset();
        Portable::GetSingleton()->Reset();
    } else if (message->type == SKSE::MessagingInterface::kPostLoadGame ||
               message->type == SKSE::MessagingInterface::kNewGame) {
        if (message->type == SKSE::MessagingInterface::kNewGame) {
            Manager::GetSingleton()->Reset();
            Portable::GetSingleton()->Reset();
        }
        if (startup.configured) {
            Manager::GetSingleton()->OnGameLoaded();
        }
    }
}

RE::BSEventNotifyControl Cooking::Startup::ProcessEvent(const SKSE::ModCallbackEvent* event,
                                                       RE::BSTEventSource<SKSE::ModCallbackEvent>*) {
    if (event && event->eventName == "FLM_SetupDone") {
        Initialize();
    }
    return RE::BSEventNotifyControl::kContinue;
}

SKSEPluginLoad(const SKSE::LoadInterface* skse) {
    SKSE::Init(skse, false);
    clib_utilsQTR::SetupLog();
    Cooking::Serialization::Initialize();
    SKSE::GetModCallbackEventSource()->AddEventSink(&Cooking::startup);
    return SKSE::GetMessagingInterface()->RegisterListener(Cooking::Startup::OnMessage);
}
