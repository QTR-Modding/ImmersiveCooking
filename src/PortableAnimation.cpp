#include "PortableAnimation.h"
#include "Config.h"
#include "DynamicAnimationFramework/API.hpp"

bool Cooking::PortableAnimation::Available() {
    static const bool carrierLoaded =
        RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESObjectANIO>(0x827, pluginFile) != nullptr;
    static const auto takeEvent = DAF_API::RequestEventID("ImmersiveCookingTake");
    return carrierLoaded && takeEvent && config.portableCookingAnimations.enabled.load();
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
    bool cookingGraph = false;
    if (!player->GetGraphVariableBool("bICPortableCookingAnimations", cookingGraph) || !cookingGraph) {
        return;
    }
    const auto motion = taking ? "ImmersiveCookingTake" : "ImmersiveCookingDrop";
    const auto event = DAF_API::RequestEventID(motion);
    if (!event) {
        return;
    }

    bool pending = false;
    if (!player->GetGraphVariableBool("bICPortableFlightPending", pending) || pending) {
        return;
    }
    const auto position = pot->GetPosition();
    if (!player->SetGraphVariableFloat("ICPotX", position.x) ||
        !player->SetGraphVariableFloat("ICPotY", position.y) ||
        !player->SetGraphVariableBool("bICPortableFlightPending", true)) {
        return;
    }

    if (!DAF_API::SendEvent(event, player->GetFormID(), item)) {
        if (!player->SetGraphVariableBool("bICPortableFlightPending", false)) {
            logger::trace("Could not clear the pending portable cooking animation.");
        }
        logger::trace("Could not play portable cooking animation '{}'", motion);
    }
}
