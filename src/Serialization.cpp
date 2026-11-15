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

// ReSharper disable once CppParameterMayBeConstPtrOrRef
void Cooking::Serialization::Save(SKSE::SerializationInterface* serialization) {
    Manager::GetSingleton()->Save(serialization);
}

// ReSharper disable once CppParameterMayBeConstPtrOrRef
void Cooking::Serialization::Load(SKSE::SerializationInterface* serialization) {
    Manager::GetSingleton()->Load(serialization);
}

void Cooking::Serialization::Revert(SKSE::SerializationInterface*) {
    Manager::GetSingleton()->Reset();
}