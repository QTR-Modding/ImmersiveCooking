#include "Portable.h"
#include "Manager.h"
#include "Hooks.h"

void Cooking::Portable::Initialize() {
    constexpr RE::FormID furnitureID = 0x805;
    menuFurniture = RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESFurniture>(furnitureID, pluginFile);
    aot = AoT_API::RequestAPI();
    client = SkyPromptAPI::RequestClientID();
    if (!menuFurniture || !aot || !client) {
        logger::error("Portable cooking requires its furniture, AoT and SkyPrompt.");
        return;
    }
    constexpr SkyPromptAPI::HandshakeKey cooking = 0x435454;
    constexpr SkyPromptAPI::HandshakeKey containerize = 0x4354525A;
    if (!SkyPromptAPI::RequestHandshake(client, cooking, containerize)) {
        logger::error("Could not register the Containerize prompt handshake.");
        return;
    }
    SKSE::GetCrosshairRefEventSource()->AddEventSink(this);
    SKSE::GetModCallbackEventSource()->AddEventSink(this);
    RE::UI::GetSingleton()->AddEventSink<RE::MenuOpenCloseEvent>(this);
}

bool Cooking::Portable::CanCook(RE::TESObjectREFR* pot) const {
    if (!pot || pot->IsDeleted() || !pot->GetBaseObject()->Is(RE::FormType::Misc) ||
        !config.GetStationLimit(pot->GetBaseObject())) {
        return false;
    }
    const auto ui = RE::UI::GetSingleton();
    if (ui->GameIsPaused() || ui->IsItemMenuOpen() || ui->IsApplicationMenuOpen() ||
        ui->IsModalMenuOpen() || ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME)) {
        return false;
    }
    std::array<AoT_API::Progress, 1> progress;
    return aot->GetProgress(pot->GetFormID(), pot->GetBaseObject()->GetFormID(), progress) &&
           progress.front().triggerID != 0;
}

void Cooking::Portable::Hide() {
    SkyPromptAPI::RemovePrompt(this, client);
    prompt.refid = 0;
}

void Cooking::Portable::UpdatePrompt(RE::TESObjectREFR* pot) {
    if (!CanCook(pot) || session.furniture) {
        Hide();
        return;
    }
    if (prompt.refid != pot->GetFormID()) {
        Hide();
        prompt.refid = pot->GetFormID();
    }
    if (!SkyPromptAPI::SendPrompt(this, client)) {
        return;
    }
}

std::span<const SkyPromptAPI::Prompt> Cooking::Portable::GetPrompts() const {
    return {&prompt, 1};
}

void Cooking::Portable::ProcessEvent(const SkyPromptAPI::PromptEvent event) const {
    if (event.type != SkyPromptAPI::kAccepted) {
        return;
    }
    const auto reference = RE::TESForm::LookupByID<RE::TESObjectREFR>(event.prompt.refid);
    if (reference) {
        const auto pot = reference->GetHandle();
        SKSE::GetTaskInterface()->AddTask([pot] {
            if (const auto ref = pot.get()) {
                GetSingleton()->Open(ref.get());
            }
        });
    }
}

void Cooking::Portable::Open(RE::TESObjectREFR* pot) {
    if (session.furniture || !CanCook(pot)) {
        return;
    }
    const auto player = RE::PlayerCharacter::GetSingleton();
    if (player->GetOccupiedFurniture() || player->IsInCombat() || player->IsOnMount() ||
        player->IsSwimming() || player->GetSitSleepState() != RE::SIT_SLEEP_STATE::kNormal) {
        return;
    }
    if (IsFull(pot)) {
        Hooks::FullMessage();
        return;
    }
    const auto furniture = player->PlaceObjectAtMe(menuFurniture, false);
    if (!furniture) {
        logger::error("Could not create the portable cooking furniture.");
        return;
    }
    session = {pot->GetHandle(), furniture->GetHandle()};
    Hide();
    if (!furniture->ActivateRef(player, 0, nullptr, 1, false)) {
        Finish();
        logger::error("Could not activate the portable cooking furniture.");
    }
}

RE::TESObjectREFRPtr Cooking::Portable::GetStation(RE::TESObjectREFR* furniture) const {
    if (furniture && furniture->GetHandle() == session.furniture) {
        return session.pot.get();
    }
    return RE::TESObjectREFRPtr(furniture);
}

void Cooking::Portable::Finish() {
    if (const auto furniture = session.furniture.get()) {
        furniture->Disable();
        furniture->SetDelete(true);
    }
    session = {};
}

void Cooking::Portable::Reset() {
    Hide();
    Finish();
}

RE::BSEventNotifyControl Cooking::Portable::ProcessEvent(const SKSE::CrosshairRefEvent* event,
                                                        RE::BSTEventSource<SKSE::CrosshairRefEvent>*) {
    if (event) {
        UpdatePrompt(event->crosshairRef.get());
    }
    return RE::BSEventNotifyControl::kContinue;
}

RE::BSEventNotifyControl Cooking::Portable::ProcessEvent(const SKSE::ModCallbackEvent* event,
                                                        RE::BSTEventSource<SKSE::ModCallbackEvent>*) {
    if (event && event->eventName == AoT_API::kReferenceUpdated) {
        const auto target = RE::CrosshairPickData::GetSingleton()->GetActiveTarget().get();
        if (target && event->sender == target.get()) {
            UpdatePrompt(target.get());
        }
    }
    return RE::BSEventNotifyControl::kContinue;
}

RE::BSEventNotifyControl Cooking::Portable::ProcessEvent(const RE::MenuOpenCloseEvent* event,
                                                        RE::BSTEventSource<RE::MenuOpenCloseEvent>*) {
    if (!event) {
        return RE::BSEventNotifyControl::kContinue;
    }
    if (event->opening) {
        Hide();
    } else {
        SKSE::GetTaskInterface()->AddTask([this, finished = event->menuName == RE::CraftingMenu::MENU_NAME] {
            if (finished) {
                Finish();
            }
            const auto target = RE::CrosshairPickData::GetSingleton()->GetActiveTarget().get();
            UpdatePrompt(target.get());
        });
    }
    return RE::BSEventNotifyControl::kContinue;
}
