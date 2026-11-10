#pragma once

namespace Cooking::Serialization {
    constexpr std::uint32_t batchRecord = 'BCHS';
    constexpr std::uint32_t version = 1;
    void Initialize();
    void Save(SKSE::SerializationInterface* serialization);
    void Load(SKSE::SerializationInterface* serialization);
    void Revert(SKSE::SerializationInterface* serialization);
}
