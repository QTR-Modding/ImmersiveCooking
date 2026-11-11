#include "Portable.h"
#include "Manager.h"

void Cooking::Portable::Initialize() {
    constexpr RE::FormID furnitureID = 0x805;
    menuFurniture = RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESFurniture>(furnitureID, pluginFile);
    aot = AoT_API::RequestAPI();
    client = SkyPromptAPI::RequestClientID();
    if (!menuFurniture || !aot || !client) {
        logger::error("Portable cooking requires its furniture, AoT and SkyPrompt.");
        return;
    }
    if (!config.promptTheme.empty() && !SkyPromptAPI::RequestTheme(client, config.promptTheme)) {
        logger::error("SkyPrompt theme '{}' could not be loaded.", config.promptTheme);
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
    if (!pot || pot->IsDeleted() || RE::PlayerCharacter::GetSingleton()->GetGrabbedRef().get() == pot ||
        !pot->GetBaseObject()->Is(RE::FormType::Misc) ||
        !config.GetStationLimit(pot->GetBaseObject())) {
        return false;
    }
    const auto ui = RE::UI::GetSingleton();
    if (ui->GameIsPaused() || ui->IsItemMenuOpen() || ui->IsApplicationMenuOpen() ||
        ui->IsModalMenuOpen() || ui->IsMenuOpen(RE::DialogueMenu::MENU_NAME)) {
        return false;
    }
    return HasHeat(pot);
}

bool Cooking::Portable::HasHeat(const RE::TESObjectREFR* pot) const {
    std::array<AoT_API::Progress, 1> progress;
    return aot->GetProgress(pot->GetFormID(), pot->GetBaseObject()->GetFormID(), progress) &&
           progress.front().triggerID != 0;
}

void Cooking::Portable::UpdateHeat(RE::TESObjectREFR* pot) const {
    if (!pot->GetBaseObject()->Is(RE::FormType::Misc) || !config.GetStationLimit(pot->GetBaseObject())) {
        return;
    }
    const auto storage = Manager::GetSingleton()->Storage();
    const auto chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetChest(pot->GetFormID()));
    if (!chest) {
        return;
    }
    const auto heated = HasHeat(pot);
    for (const auto& [item, count] : chest->GetInventoryCounts()) {
        if (count <= 0 || !IsBatchItem(item)) {
            continue;
        }
        const auto batch = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetChest(item->GetFormID()));
        if (!batch) {
            continue;
        }
        const auto cooling = CountItems(batch, config.cooling);
        if (heated && cooling > 0) {
            batch->RemoveItem(config.cooling, cooling, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
        } else if (!heated && cooling == 0) {
            batch->AddObjectToContainer(config.cooling, nullptr, 1, nullptr);
        }
    }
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
    config.ApplyRecipes(menuFurniture, pot->GetBaseObject());
    const auto player = RE::PlayerCharacter::GetSingleton();
    const auto furniture = player->PlaceObjectAtMe(menuFurniture, false);
    if (!furniture) {
        logger::error("Could not create the portable cooking furniture.");
        return;
    }
    session = {pot->GetHandle(), furniture->GetHandle()};
    Hide();
    if (!furniture->ActivateRef(player, 0, nullptr, 1, false) ||
        player->GetOccupiedFurniture() != session.furniture) {
        Finish();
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
        if (const auto pot = event->sender ? event->sender->As<RE::TESObjectREFR>() : nullptr) {
            UpdateHeat(pot);
        }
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
