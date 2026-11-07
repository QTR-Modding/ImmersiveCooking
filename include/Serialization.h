#pragma once
namespace Cooking::Serialization {
    constexpr auto recordType = 'TJOB';
    constexpr std::uint32_t recordVersion = 2;
    void Install();
}