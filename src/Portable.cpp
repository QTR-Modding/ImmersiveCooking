#include "Portable.h"
#include "Manager.h"

void Cooking::Portable::Initialize() {
    constexpr RE::FormID furnitureID = 0x805;
    menuFurniture = RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESFurniture>(furnitureID, pluginFile);
    constexpr RE::FormID cookingKeywordID = 0x80D;
    cookingKeyword = RE::TESDataHandler::GetSingleton()->LookupForm<RE::BGSKeyword>(cookingKeywordID, pluginFile);
    const auto data = RE::TESDataHandler::GetSingleton();
    constexpr RE::FormID hasContentsID = 0x80F;
    constexpr RE::FormID alwaysID = 0x810;
    hasContentsPerk = data->LookupForm<RE::BGSPerk>(hasContentsID, pluginFile);
    alwaysPerk = data->LookupForm<RE::BGSPerk>(alwaysID, pluginFile);
    EnableCookwareModelCloning();
    aot = AoT_API::RequestAPI();
    client = SkyPromptAPI::RequestClientID();
    if (!menuFurniture || !aot || !client) {
        logger::error("Portable cooking requires its furniture, AoT and SkyPrompt.");
        return;
    }
    constexpr auto theme = "Immersive Cooking";
    if (!SkyPromptAPI::RequestTheme(client, theme)) {
        logger::error("SkyPrompt theme '{}' could not be loaded.", theme);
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

void Cooking::Portable::EnableCookwareModelCloning() {
    for (const auto& [form, station] : config.stations) {
        const auto cookware = form->As<RE::TESObjectMISC>();
        if (!cookware || !station.limit) {
            continue;
        }

        const auto path = cookware->GetModel();
        RE::NiPointer<RE::NiNode> model;
        if (RE::BSModelDB::Demand(path, model, {}) != RE::BSResource::ErrorCode::kNone || !model) {
            logger::warn("Could not load {} to enable model cloning.", path);
            continue;
        }
        if (const auto flags = model->GetExtraData<RE::BSXFlags>("BSX")) {
            using Flag = RE::BSXFlags::Flag;
            flags->SetFlags(static_cast<Flag>(std::to_underlying(flags->GetFlags()) | std::to_underlying(Flag::kAddon)));
        }
    }
}

bool Cooking::Portable::CanCook(RE::TESObjectREFR* pot) const {
    if (!config.portableCooking.load() || !pot || pot->IsDeleted() ||
        RE::PlayerCharacter::GetSingleton()->GetGrabbedRef().get() == pot ||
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
    if (!aot->GetProgress(pot->GetFormID(), pot->GetBaseObject()->GetFormID(), progress)) {
        return false;
    }
    const auto trigger = progress.front().triggerID;
    return trigger && (!hasContentsPerk || trigger != hasContentsPerk->GetFormID()) &&
           (!alwaysPerk || trigger != alwaysPerk->GetFormID());
}

void Cooking::Portable::UpdateCookingLink(const RE::FormID chestID) const {
    if (!cookingKeyword || !chestID) {
        return;
    }
    const auto storage = Manager::GetSingleton()->Storage();
    const auto pot = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetLinkedForm(chestID));
    if (!pot || !pot->GetBaseObject()->Is(RE::FormType::Misc) || !config.GetStationLimit(pot->GetBaseObject())) {
        return;
    }
    const auto chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(chestID);
    SetCookingLink(pot, chest && HasPlayableContents(chest));
}

bool Cooking::Portable::HasPlayableContents(RE::TESObjectREFR* chest) {
    const auto changes = chest->GetInventoryChanges(true);
    return changes && changes->entryList && std::ranges::any_of(*changes->entryList, [](const auto entry) {
        return entry && entry->object && entry->countDelta > 0 && entry->object->GetPlayable();
    });
}

void Cooking::Portable::SetCookingLink(RE::TESObjectREFR* pot, const bool cooking) const {
    const auto target = cooking ? pot : nullptr;
    if (cookingKeyword && pot->GetLinkedRef(cookingKeyword) != target) {
        pot->extraList.SetLinkedRef(target, cookingKeyword);
    }
}

void Cooking::Portable::UpdateHeat(RE::TESObjectREFR* pot) const {
    if (!pot->GetBaseObject()->Is(RE::FormType::Misc) || !config.GetStationLimit(pot->GetBaseObject())) {
        return;
    }
    const auto storage = Manager::GetSingleton()->Storage();
    const auto chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetChest(pot->GetFormID()));
    if (!chest) {
        SetCookingLink(pot, false);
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
    SetCookingLink(pot, HasPlayableContents(chest));
}

void Cooking::Portable::Hide() {
    if (prompt.refid) {
        SkyPromptAPI::RemovePrompt(this, client);
        prompt.refid = 0;
    }
}

void Cooking::Portable::UpdatePrompt(RE::TESObjectREFR* pot) {
    if (!CanCook(pot) || IsFull(pot)) {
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
    const SKSE::CrosshairRefEvent clear{};
    SKSE::GetCrosshairRefEventSource()->SendEvent(&clear);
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
    } else if (event->menuName == RE::CraftingMenu::MENU_NAME && session.furniture) {
        SKSE::GetTaskInterface()->AddTask([this] { Finish(); });
    }
    return RE::BSEventNotifyControl::kContinue;
}
