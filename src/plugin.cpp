#include "Hooks.h"
#include "MCP.h"
#include "Manager.h"
#include "Portable.h"
#include "QuickLoot.h"
#include "Serialization.h"
#include "CLibUtilsQTR/Logging.hpp"


namespace {
    // ReSharper disable once CppParameterMayBeConstPtrOrRef
    void OnMessage(SKSE::MessagingInterface::Message* message) {
        if (message->type == SKSE::MessagingInterface::kDataLoaded) {
            if (!Cooking::config.Load()) {
                logger::error("ImmersiveCooking.esp or configured recipes could not be loaded.");
                return;
            }
            if (!Cooking::Manager::GetSingleton()->Initialize()) return;

            Cooking::Hooks::Install();
            Cooking::InstallQuickLoot();
            Cooking::MCP::Register();
            Cooking::Portable::GetSingleton()->Initialize();

            const auto events = RE::ScriptEventSourceHolder::GetSingleton();
            events->AddEventSink<RE::TESContainerChangedEvent>(Cooking::Manager::GetSingleton());
            events->AddEventSink<RE::TESFurnitureEvent>(Cooking::Manager::GetSingleton());
        }
        if (message->type == SKSE::MessagingInterface::kPreLoadGame ||
            message->type == SKSE::MessagingInterface::kNewGame) {
            Cooking::Manager::GetSingleton()->Reset();
            Cooking::Portable::GetSingleton()->Reset();
        }
        if (message->type == SKSE::MessagingInterface::kPostLoadGame ||
            message->type == SKSE::MessagingInterface::kNewGame) {
            const auto manager = Cooking::Manager::GetSingleton();
            if (manager->Storage()) {
                manager->OnGameLoaded();
            }
        }
    }
}


SKSEPluginLoad(const SKSE::LoadInterface* skse) {
    SKSE::Init(skse, false);
    clib_utilsQTR::SetupLog();
    Cooking::Serialization::Initialize();
    return SKSE::GetMessagingInterface()->RegisterListener(OnMessage);
}