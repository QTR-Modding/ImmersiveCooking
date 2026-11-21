#include "PortableAnimation.h"
#include "Config.h"
#include "DynamicAnimationFramework/API.hpp"
#include <charconv>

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
    if (const auto ui = RE::UI::GetSingleton();
        ui->GameIsPaused() && ui->IsMenuOpen(RE::ContainerMenu::MENU_NAME)) {
        pendingTake = PendingTake{pot->GetHandle(), item->GetFormID()};
        return;
    }
    Play(pot, item->GetFormID(), true);
}

void Cooking::PortableAnimation::PlayPendingTake() {
    const auto pending = std::exchange(pendingTake, std::nullopt);
    if (pending && Available()) {
        if (const auto pot = pending->pot.get()) {
            Play(pot.get(), pending->item, true);
        }
    }
}

void Cooking::PortableAnimation::Play(RE::TESObjectREFR* pot, const RE::FormID item, const bool taking) {
    const auto now = std::chrono::steady_clock::now();
    if ((flight && now < flight->end) || !pot->Get3D() || !RE::PlayerCamera::GetSingleton()->IsInThirdPerson()) {
        return;
    }
    const auto player = RE::PlayerCharacter::GetSingleton();
    bool cookingGraph = false;
    if (!player->GetGraphVariableBool("bICPortableCookingAnimations", cookingGraph) || !cookingGraph) {
        return;
    }
    const char* motion = "ImmersiveCookingTake";
    if (!taking) {
        const auto offset = pot->GetPosition() - player->GetPosition();
        motion = std::hypot(offset.x, offset.y) <= 75.0f ? "ImmersiveCookingCloseDrop" : "ImmersiveCookingUnderhandToss";
    }
    const auto event = DAF_API::RequestEventID(motion);
    if (!event) {
        return;
    }
    player->AddAnimationGraphEventSink(this);
    const auto duration = DAF_API::SendEvent(event, player->GetFormID(), item);
    if (duration > 0) {
        flight = Flight{
            .pot = pot->GetHandle(),
            .taking = taking,
            .end = now + std::chrono::milliseconds(duration)
        };
    }
}

void Cooking::PortableAnimation::Reset() {
    pendingTake.reset();
    flight.reset();
}

RE::BSEventNotifyControl Cooking::PortableAnimation::ProcessEvent(
    const RE::BSAnimationGraphEvent* event, RE::BSTEventSource<RE::BSAnimationGraphEvent>*) {
    if (event->tag == "ICPortableIngredientFlight" && !event->payload.empty()) {
        const auto begin = event->payload.data();
        const auto end = begin + event->payload.size();
        float progress{};
        float lift{};
        const auto [separator, progressError] = std::from_chars(begin, end, progress);
        if (progressError == std::errc{} && separator != end && *separator == ' ') {
            const auto [last, liftError] = std::from_chars(separator + 1, end, lift);
            if (liftError == std::errc{} && last == end) {
                SKSE::GetTaskInterface()->AddTask([this, progress, lift] { UpdateFlight(progress, lift); });
            }
        }
    }
    return RE::BSEventNotifyControl::kContinue;
}

void Cooking::PortableAnimation::UpdateFlight(const float progress, const float lift) {
    if (!flight) {
        return;
    }
    const auto pot = flight->pot.get();
    const auto pot3D = pot ? pot->Get3D() : nullptr;
    const auto player3D = RE::PlayerCharacter::GetSingleton()->Get3D(false);
    const auto prop = player3D ? player3D->GetObjectByName("ICIngredientAttach") : nullptr;
    if (!pot3D || !prop || !prop->parent) {
        return;
    }
    const auto height = static_cast<float>(pot->GetBaseObject()->boundData.boundMax.z);
    const auto potPosition = pot3D->world * RE::NiPoint3{0.0f, 0.0f, height};
    const auto& handTransform = prop->parent->world;
    if (!flight->origin) {
        flight->origin = flight->taking ? prop->local.translate : prop->world.translate;
    }
    const auto from = flight->taking ? potPosition : *flight->origin;
    const auto to = flight->taking ? handTransform * *flight->origin : potPosition;
    auto position = from + (to - from) * progress;
    position.z += lift;
    prop->local.translate = handTransform.Invert() * position;
    RE::NiUpdateData update{};
    update.flags.set(RE::NiUpdateData::Flag::kDisableCollision);
    prop->Update(update);
}
