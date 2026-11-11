#include "Serialization.h"
#include "Manager.h"

void Cooking::Serialization::Initialize() {
    const auto serialization = SKSE::GetSerializationInterface();
    serialization->SetUniqueID('CTTC');
    serialization->SetSaveCallback(Save);
    serialization->SetLoadCallback(Load);
    serialization->SetRevertCallback(Revert);
}

void Cooking::Serialization::Save(SKSE::SerializationInterface* serialization) {
    Manager::GetSingleton()->Save(serialization);
}

void Cooking::Serialization::Load(SKSE::SerializationInterface* serialization) {
    std::uint32_t type, recordVersion, length;
    while (serialization->GetNextRecordInfo(type, recordVersion, length)) {
        if (type == batchRecord && recordVersion == version) {
            Manager::GetSingleton()->Load(serialization, length);
        }
    }
}

void Cooking::Serialization::Revert(SKSE::SerializationInterface*) {
    Manager::GetSingleton()->Reset();
}

void Cooking::Manager::Save(SKSE::SerializationInterface* serialization) const {
    std::shared_lock lock(mutex);
    if (!serialization->OpenRecord(Serialization::batchRecord, Serialization::version)) {
        logger::error("Could not save cooking recipes.");
        return;
    }
    for (const auto& [chest, recipe] : batchRecipes) {
        const std::array ids{chest, recipe->GetFormID()};
        if (!serialization->WriteRecordData(ids.data(), sizeof(ids))) {
            logger::error("Could not save cooking recipe for chest {:08X}.", chest);
            return;
        }
    }
}

void Cooking::Manager::Load(SKSE::SerializationInterface* serialization, const std::uint32_t length) {
    std::array<RE::FormID, 2> ids;
    if (length % sizeof(ids) != 0) {
        logger::error("Cooking recipe record has an invalid length.");
        return;
    }
    std::unique_lock lock(mutex);
    for (std::uint32_t offset = 0; offset < length; offset += sizeof(ids)) {
        if (serialization->ReadRecordData(ids.data(), sizeof(ids)) != sizeof(ids)) {
            logger::error("Could not load cooking recipes.");
            return;
        }
        RE::FormID chest{}, recipeID{};
        if (!serialization->ResolveFormID(ids[0], chest) || !serialization->ResolveFormID(ids[1], recipeID)) {
            continue;
        }
        if (const auto recipe = RE::TESForm::LookupByID<RE::BGSConstructibleObject>(recipeID)) {
            batchRecipes[chest] = recipe;
        }
    }
}
