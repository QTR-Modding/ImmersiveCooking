#include "Portable.h"
#include "Hooks.h"
#include "Manager.h"

void Cooking::Portable::Initialize() {
    menuFurniture = RE::TESDataHandler::GetSingleton()->LookupForm<RE::TESFurniture>(0x805, pluginFile);
    cookingKeyword = RE::TESDataHandler::GetSingleton()->LookupForm<RE::BGSKeyword>(0x80D, pluginFile);
    const auto data = RE::TESDataHandler::GetSingleton();
    hasContentsPerk = data->LookupForm<RE::BGSPerk>(0x80F, pluginFile);
    alwaysPerk = data->LookupForm<RE::BGSPerk>(0x810, pluginFile);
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

void Cooking::Portable::OnArtAttached(RE::TESObjectREFR* pot, RE::NiAVObject* artwork) {
    const auto artNode = artwork->AsNode();
    if (const auto base = pot->GetBaseObject();
        artNode && base && base->Is(RE::FormType::Misc) && config.GetStationSettings(base)) {
        SKSE::GetTaskInterface()->AddTask([handle = pot->GetHandle(), attachedArt = RE::NiPointer<RE::NiNode>{artNode}] {
            const auto target = handle.get();
            if (!target) {
                return;
            }
            const auto potModel = target->Get3D();
            for (auto node = attachedArt->parent; node; node = node->parent) {
                if (node == potModel) {
                    UpdateIngredientArt(target.get(), attachedArt.get(), false);
                    return;
                }
            }
        });
    }
}

void Cooking::Portable::RefreshIngredientArt(RE::TESObjectREFR* pot) {
    if (!pot->GetBaseObject()->Is(RE::FormType::Misc)) {
        return;
    }
    const auto target = pot->GetHandle();
    RE::ProcessLists::GetSingleton()->ForEachModelEffect([&](RE::ModelReferenceEffect* effect) {
        if (effect->target == target) {
            const auto artwork = effect->Get3D();
            if (const auto artNode = artwork ? artwork->AsNode() : nullptr) {
                UpdateIngredientArt(pot, artNode, true);
            }
        }
        return RE::BSContainer::ForEachResult::kContinue;
    });
}

void Cooking::Portable::UpdateIngredientArt(RE::TESObjectREFR* pot, RE::NiNode* artwork, const bool existingOnly) {
    constexpr auto nodeName = "ICBatchIngredient";
    if (const auto previous = artwork->GetObjectByName(nodeName)) {
        artwork->DetachChild(previous);
    } else if (existingOnly) {
        return;
    }

    const auto storage = Manager::GetSingleton()->Storage();
    const auto chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetChest(pot->GetFormID()));
    const auto changes = chest ? chest->GetInventoryChanges(true) : nullptr;
    const auto potModel = pot->Get3D();
    if (!potModel || !changes || !changes->entryList) {
        return;
    }

    for (const auto entry : *changes->entryList) {
        if (!entry || !entry->object || entry->countDelta <= 0 || !IsBatchItem(entry->object)) {
            continue;
        }
        const auto batch = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetChest(entry->object->GetFormID()));
        const auto ingredients = batch ? FindIngredients(batch) : nullptr;
        if (!ingredients) {
            continue;
        }
        const auto contents = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetChest(ingredients->GetFormID()));
        const auto ingredient = contents ? Manager::SelectIngredient(contents) : nullptr;
        const auto model = ingredient ? ingredient->As<RE::TESModelTextureSwap>() : nullptr;
        const auto path = model ? model->GetModel() : nullptr;
        RE::NiPointer<RE::NiNode> source;
        if (!path || !*path || RE::BSModelDB::Demand(path, source, {}) != RE::BSResource::ErrorCode::kNone || !source) {
            continue;
        }

        const RE::NiPointer<RE::NiNode> visual{RE::NiNode::Create(1)};
        if (!visual) {
            continue;
        }
        visual->name = nodeName;
        const auto top = potModel->world * RE::NiPoint3{0.f, 0.f, static_cast<float>(pot->GetBaseObject()->boundData.boundMax.z)};
        visual->local.translate = artwork->world.Invert() * top;
        const auto sourceInverse = source->world.Invert();
        RE::BSVisit::TraverseScenegraphGeometries(source.get(), [&](RE::BSGeometry* geometry) {
            if (const auto clone = static_cast<RE::NiAVObject*>(geometry->Clone())) {
                clone->collisionObject.reset();
                clone->local = sourceInverse * geometry->world;
                visual->AttachChild(clone, true);
            }
            return RE::BSVisit::BSVisitControl::kContinue;
        });
        RE::NiUpdateData update{};
        visual->PreAttachUpdate(artwork, update);
        artwork->AttachChild(visual.get(), true);
        logger::info("Cookware {:08X} ingredient {:08X} deferred attachment={}.", pot->GetFormID(), ingredient->GetFormID(),
                     visual->parent == artwork);
        return;
    }
}

const Cooking::StationSettings* Cooking::Portable::GetCookableStationSettings(RE::TESObjectREFR* pot) const {
    if (!config.portableCooking.enabled.load() || !pot || pot->IsDeleted() ||
        RE::PlayerCharacter::GetSingleton()->GetGrabbedRef().get() == pot ||
        !pot->GetBaseObject()->Is(RE::FormType::Misc)) {
        return nullptr;
    }
    const auto a_settings = config.GetStationSettings(pot->GetBaseObject());
    if (!a_settings) {
        return nullptr;
    }
    if (const auto ui = RE::UI::GetSingleton(); ui->GameIsPaused() || ui->IsItemMenuOpen() ||
                                                ui->IsApplicationMenuOpen() || ui->IsModalMenuOpen() || ui->IsMenuOpen(
                                                    RE::DialogueMenu::MENU_NAME)) {
        return nullptr;
    }
    return HasHeat(pot) ? a_settings : nullptr;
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
    const auto chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(chestID);
    if (const auto base = chest ? chest->GetBaseObject() : nullptr; base && !base->Is(RE::FormType::Container)) {
        return;
    }
    const auto pot = Manager::GetSingleton()->GetLinkedReference(chestID);
    if (!pot || !pot->GetBaseObject()->Is(RE::FormType::Misc) || !config.GetStationSettings(pot->GetBaseObject())) {
        return;
    }
    SetCookingLink(pot, chest && HasPlayableContents(chest));
}

void Cooking::Portable::SetCookingLink(RE::TESObjectREFR* pot, const bool cooking) const {
    if (const auto target = cooking ? pot : nullptr; cookingKeyword && pot->GetLinkedRef(cookingKeyword) != target) {
        pot->extraList.SetLinkedRef(target, cookingKeyword);
    }
}

void Cooking::Portable::UpdateHeat(RE::TESObjectREFR* pot) const {
    if (!pot->GetBaseObject()->Is(RE::FormType::Misc) || !config.GetStationSettings(pot->GetBaseObject())) {
        return;
    }
    const auto storage = Manager::GetSingleton()->Storage();
    const auto chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetChest(pot->GetFormID()));
    const auto changes = chest ? chest->GetInventoryChanges(true) : nullptr;
    if (!changes || !changes->entryList) {
        SetCookingLink(pot, false);
        return;
    }
    const auto heated = HasHeat(pot);
    for (const auto entry : *changes->entryList) {
        if (!entry || !entry->object || entry->countDelta <= 0 || !IsBatchItem(entry->object)) {
            continue;
        }
        const auto batch = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetChest(entry->object->GetFormID()));
        if (!batch) {
            continue;
        }
        if (const auto cooling = CountItems(batch, config.cooling); heated && cooling > 0) {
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
    const auto a_settings = GetCookableStationSettings(pot);
    if (!a_settings || IsFull(pot, a_settings->limit)) {
        Hide();
        return;
    }
    if (prompt.refid != pot->GetFormID()) {
        Hide();
        prompt.refid = pot->GetFormID();
    }
    if (!SkyPromptAPI::SendPrompt(this, client)) {
        logger::trace("Could not send the portable cooking prompt.");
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
    if (const auto reference = RE::TESForm::LookupByID<RE::TESObjectREFR>(event.prompt.refid)) {
        const auto pot = reference->GetHandle();
        SKSE::GetTaskInterface()->AddTask([pot] {
            if (const auto ref = pot.get()) {
                GetSingleton()->Open(ref.get());
            }
        });
    }
}

void Cooking::Portable::Open(RE::TESObjectREFR* pot) {
    const auto a_settings = session.furniture ? nullptr : GetCookableStationSettings(pot);
    if (!a_settings) {
        return;
    }
    if (IsFull(pot, a_settings->limit)) {
        Hooks::FullMessage();
        return;
    }
    config.AddRecipeKeywordsToStation(menuFurniture, *a_settings, true);
    const auto player = RE::PlayerCharacter::GetSingleton();
    const auto furniture = player->PlaceObjectAtMe(menuFurniture, false);
    if (!furniture) {
        logger::error("Could not create the portable cooking furniture.");
        return;
    }
    session = {.pot = pot->GetHandle(), .furniture = furniture->GetHandle()};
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
