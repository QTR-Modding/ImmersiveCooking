#include "PortableAnimation.h"
#include "Config.h"
#include "DynamicAnimationFramework/API.hpp"

bool Cooking::PortableAnimation::Available() {
    static const bool available = GetModuleHandleW(L"DynamicAnimationFrameworkSE.dll") &&
                                  RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESObjectANIO>(0x827, pluginFile);
    return available && config.portableCookingAnimations.enabled.load();
}

void Cooking::PortableAnimation::PlayDrop(RE::TESObjectREFR* pot, const RE::TESBoundObject* item) {
    Play(pot, item->GetFormID(), false);
}

void Cooking::PortableAnimation::PlayTake(RE::TESObjectREFR* pot, const RE::TESBoundObject* item) {
    Play(pot, item->GetFormID(), true);
}

void Cooking::PortableAnimation::Play(RE::TESObjectREFR* pot, const RE::FormID item, const bool taking) {
    if (!pot->Get3D()) {
        return;
    }
    const auto camera = RE::PlayerCamera::GetSingleton();
    if (!camera->IsInThirdPerson() &&
        (!camera->currentState || camera->currentState->id != RE::CameraState::kFurniture)) {
        return;
    }
    const auto player = RE::PlayerCharacter::GetSingleton();
    if (player->GetOccupiedFurniture() && player->IsAnimationDriven()) {
        return;
    }
    bool pending = false;
    if (!player->GetGraphVariableBool("bICPortableFlightPending", pending) || pending) {
        return;
    }
    const auto event = DAF_API::RequestEventID(taking ? "ImmersiveCookingTake" : "ImmersiveCookingDrop");
    if (!event) {
        return;
    }
    const auto position = pot->GetPosition();
    if (!player->SetGraphVariableFloat("ICPotX", position.x) ||
        !player->SetGraphVariableFloat("ICPotY", position.y) ||
        !player->SetGraphVariableBool("bICPortableFlightPending", true)) {
        return;
    }

    if (!DAF_API::SendEvent(event, player->GetFormID(), item) &&
        !player->SetGraphVariableBool("bICPortableFlightPending", false)) {
        logger::trace("Could not clear the pending portable cooking animation.");
    }
}