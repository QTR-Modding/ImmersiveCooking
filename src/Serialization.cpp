#include "Serialization.h"
#include "Manager.h"

void Cooking::Serialization::Initialize() {
    if (!Manager::GetSingleton()->RegisterSerialization()) {
        logger::error("Could not register cooking recipes.");
        return;
    }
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
    Manager::GetSingleton()->Load(serialization);
}

void Cooking::Serialization::Revert(SKSE::SerializationInterface*) {
    Manager::GetSingleton()->Reset();
}

bool Cooking::Manager::RegisterSerialization() {
    using ::Serialization::V2::Type;
    return records.Register(Serialization::batchRecord, Serialization::version, batchRecipes, Type::FormID, Type::FormID);
}

void Cooking::Manager::Save(SKSE::SerializationInterface* serialization) const {
    std::shared_lock lock(mutex);
    if (!records.Save(serialization)) {
        logger::error("Could not save cooking recipes.");
    }
}

void Cooking::Manager::Load(SKSE::SerializationInterface* serialization) {
    std::unique_lock lock(mutex);
    if (!records.Load(serialization)) {
        logger::error("Could not load cooking recipes.");
    }
}
