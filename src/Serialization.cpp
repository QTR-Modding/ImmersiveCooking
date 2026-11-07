#include "Serialization.h"
#include "Manager.h"

void Cooking::Manager::Save(SKSE::SerializationInterface* stream) {
    std::shared_lock lock(mutex);
    if (!stream->OpenRecord(Serialization::recordType, Serialization::recordVersion)) return;
    const auto count = static_cast<std::uint32_t>(jobs.size());
    if (!stream->WriteRecordData(count)) return;
    for (const auto& [fake, job] : jobs) {
        const auto chest = job.chest.get();
        const auto chestID = chest ? chest->GetFormID() : 0;
        const auto n = static_cast<std::uint32_t>(job.ingredients.size());
        if (!stream->WriteRecordData(fake) || !stream->WriteRecordData(job.pot) ||
            !stream->WriteRecordData(chestID) || !stream->WriteRecordData(n))
            return;
        for (const auto& ingredient : job.ingredients) {
            const auto id = ingredient.item->GetFormID();
            if (!stream->WriteRecordData(id) || !stream->WriteRecordData(ingredient.count)) return;
        }
    }
}
void Cooking::Manager::Load(SKSE::SerializationInterface* stream) {
    Reset();
    std::uint32_t type, version, length;
    while (stream->GetNextRecordInfo(type, version, length)) {
        if (type != Serialization::recordType || version != Serialization::recordVersion) continue;
        std::uint32_t count;
        if (stream->ReadRecordData(count) != sizeof(count)) return;
        for (std::uint32_t i = 0; i < count; ++i) {
            RE::FormID fake, potID, chestID;
            std::uint32_t n;
            if (stream->ReadRecordData(fake) != sizeof(fake) ||
                stream->ReadRecordData(potID) != sizeof(potID) ||
                stream->ReadRecordData(chestID) != sizeof(chestID) || stream->ReadRecordData(n) != sizeof(n))
                return;
            Job job;
            // Containerize can replace a saved MISC fake; its chest retains the job identity.
            job.fake = fake;
            bool valid = potID && stream->ResolveFormID(potID, job.pot);
            RE::FormID resolvedChest{};
            if (stream->ResolveFormID(chestID, resolvedChest)) {
                if (const auto chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(resolvedChest))
                    job.chest = chest->CreateRefHandle();
                else
                    valid = false;
            } else
                valid = false;
            for (std::uint32_t j = 0; j < n; ++j) {
                RE::FormID id, resolved{};
                std::int32_t amount;
                if (stream->ReadRecordData(id) != sizeof(id) || stream->ReadRecordData(amount) != sizeof(amount))
                    return;
                if (stream->ResolveFormID(id, resolved)) {
                    if (const auto item = RE::TESForm::LookupByID<RE::TESBoundObject>(resolved)) {
                        job.ingredients.push_back({.item = item, .count = amount});
                        continue;
                    }
                }
                valid = false;
            }
            if (valid)
                jobs.emplace(job.fake, std::move(job));
            else
                logger::error("Could not restore cooking batch {:08X}; a required form is missing.", fake);
        }
    }
}

void Cooking::Serialization::Install() {
    const auto stream = SKSE::GetSerializationInterface();
    stream->SetUniqueID('TCOO');
    stream->SetSaveCallback([](auto* value) { Manager::GetSingleton()->Save(value); });
    stream->SetLoadCallback([](auto* value) { Manager::GetSingleton()->Load(value); });
    stream->SetRevertCallback([](auto*) { Manager::GetSingleton()->Reset(); });
}
