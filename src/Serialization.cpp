#include "Serialization.h"

#include "Jobs.h"
namespace {
    constexpr auto recordType = 'TJOB';
    constexpr std::uint32_t recordVersion = 1;
}
namespace Cooking {
    void Jobs::Save(SKSE::SerializationInterface* stream) {
        std::shared_lock lock(mutex);
        if (!stream->OpenRecord(recordType, recordVersion)) return;
        const auto count = static_cast<std::uint32_t>(jobs.size());
        if (!stream->WriteRecordData(count)) return;
        for (const auto& [fake, job] : jobs) {
            const auto station = job.station.get();
            const auto stationID = station ? station->GetFormID() : 0;
            const auto chest = job.chest.get();
            const auto chestID = chest ? chest->GetFormID() : 0;
            const auto n = static_cast<std::uint32_t>(job.ingredients.size());
            if (!stream->WriteRecordData(fake) || !stream->WriteRecordData(stationID) ||
                !stream->WriteRecordData(chestID) || !stream->WriteRecordData(n))
                return;
            for (const auto& ingredient : job.ingredients) {
                const auto id = ingredient.item->GetFormID();
                if (!stream->WriteRecordData(id) || !stream->WriteRecordData(ingredient.count)) return;
            }
        }
    }
    void Jobs::Load(SKSE::SerializationInterface* stream) {
        Reset();
        std::uint32_t type, version, length;
        while (stream->GetNextRecordInfo(type, version, length)) {
            if (type != recordType || version != recordVersion) continue;
            std::uint32_t count;
            if (stream->ReadRecordData(count) != sizeof(count)) return;
            for (std::uint32_t i = 0; i < count; ++i) {
                RE::FormID fake, stationID, chestID;
                std::uint32_t n;
                if (stream->ReadRecordData(fake) != sizeof(fake) ||
                    stream->ReadRecordData(stationID) != sizeof(stationID) ||
                    stream->ReadRecordData(chestID) != sizeof(chestID) || stream->ReadRecordData(n) != sizeof(n))
                    return;
                Job job;
                // Containerize can replace a saved MISC fake; its chest retains the job identity.
                job.fake = fake;
                RE::FormID resolvedStation{};
                bool valid = stream->ResolveFormID(stationID, resolvedStation);
                if (const auto station = RE::TESForm::LookupByID<RE::TESObjectREFR>(resolvedStation))
                    job.station = station->CreateRefHandle();
                else
                    valid = false;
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
                            job.ingredients.push_back({item, amount});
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
}
namespace Cooking::Serialization {
    void Install() {
        const auto stream = SKSE::GetSerializationInterface();
        stream->SetUniqueID('TCOO');
        stream->SetSaveCallback([](auto* value) { Jobs::Get().Save(value); });
        stream->SetLoadCallback([](auto* value) { Jobs::Get().Load(value); });
        stream->SetRevertCallback([](auto*) { Jobs::Get().Reset(); });
    }
}
