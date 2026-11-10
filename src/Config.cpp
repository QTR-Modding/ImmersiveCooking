#include "Config.h"
#include <ClibUtil/distribution.hpp>
#include "CLibUtilsQTR/PresetHelpers/PresetHelpersTXT.hpp"

std::vector<const CSimpleIniA::TKeyVal::value_type*> Cooking::GetEntries(const CSimpleIniA& ini, const char* section) {
    std::vector<const CSimpleIniA::TKeyVal::value_type*> entries;
    if (const auto values = ini.GetSection(section)) {
        entries.reserve(values->size());
        for (const auto& entry : *values) entries.push_back(&entry);
        std::ranges::sort(entries, {}, [](const auto entry) { return entry->first.nOrder; });
    }
    return entries;
}

bool Cooking::Config::Load() {
    const auto data = RE::TESDataHandler::GetSingleton();
    if (!std::filesystem::is_directory(presetsPath)) {
        logger::error("Cooking preset folder '{}' is missing.", presetsPath);
        return false;
    }
    CSimpleIniA ini;
    ini.SetUnicode();
    ini.SetMultiKey();
    for (const auto& file : clib_util::distribution::get_configs(presetsPath)) {
        if (ini.LoadFile(file.c_str()) < 0) {
            logger::error("Could not read cooking preset '{}'.", file);
            return false;
        }
    }
    CSimpleIniA::TNamesDepend themes;
    if (ini.GetAllValues("SkyPrompt", "Theme", themes)) {
        themes.sort(CSimpleIniA::Entry::LoadOrder());
        promptTheme = themes.back().pItem;
    }
    for (const auto [key, color] : std::array{
             std::pair{"TitleColor", &lorebox.title}, std::pair{"CookingColor", &lorebox.cooking},
             std::pair{"CoolingColor", &lorebox.cooling}, std::pair{"SeparatorColor", &lorebox.separator}}) {
        CSimpleIniA::TNamesDepend values;
        if (ini.GetAllValues("Lorebox", key, values)) {
            values.sort(CSimpleIniA::Entry::LoadOrder());
            *color = SKSE::stl::utf8_to_utf16(values.back().pItem).value_or(*color);
        }
    }
    constexpr RE::FormID batchID = 0x800;
    constexpr RE::FormID timerID = 0x801;
    constexpr RE::FormID readyID = 0x802;
    constexpr RE::FormID ingredientsID = 0x804;
    constexpr RE::FormID coolingID = 0x806;
    batch = data->LookupForm<RE::TESObjectMISC>(batchID, pluginFile);
    timer = data->LookupForm<RE::TESObjectMISC>(timerID, pluginFile);
    ready = data->LookupForm<RE::TESObjectMISC>(readyID, pluginFile);
    cooling = data->LookupForm<RE::TESObjectMISC>(coolingID, pluginFile);
    loreKeyword = RE::BGSKeyword::CreateKeyword("LoreBox_CookingTakesTime");
    if (batch && loreKeyword) batch->As<RE::TESObjectMISC>()->AddKeyword(loreKeyword);
    ingredients = data->LookupForm<RE::TESObjectMISC>(ingredientsID, pluginFile);
    PresetHelpers::TXT_Helpers::GatherForms("Data/SKSE/Plugins/Containerize/formGroups");
    PresetHelpers::TXT_Helpers::GatherForms("Data/SKSE/Plugins/CookingTakesTime/formGroups");
    if (!LoadStations(ini)) return false;
    for (const auto entry : GetEntries(ini, "CookingTimes")) {
        const auto group = PresetHelpers::formGroups.find(entry->first.pItem);
        if (group == PresetHelpers::formGroups.end()) {
            logger::error("Cooking form group '{}' does not exist.", entry->first.pItem);
            return false;
        }
        const std::string_view amount(entry->second);
        float hours{};
        const auto parsed = std::from_chars(amount.data(), amount.data() + amount.size(), hours);
        if (parsed.ec != std::errc{} || parsed.ptr != amount.data() + amount.size() || !std::isfinite(hours) ||
            hours <= 0) {
            logger::error("Cooking time for '{}' must be a positive finite number.", entry->first.pItem);
            return false;
        }
        auto editorID = std::format("AoT_NKW_{}", 1.f / hours);
        std::ranges::replace(editorID, '.', '_');
        clib_util::string::replace_all(editorID, "-", "minus_");
        clib_util::string::replace_all(editorID, "+", "plus_");
        const auto keyword = RE::TESForm::LookupByEditorID<RE::BGSKeyword>(editorID);
        if (!keyword) {
            logger::error("Cooking keyword '{}' does not exist.", editorID);
            return false;
        }
        for (const auto id : group->second) {
            const auto food = FormReader::GetFormByID<RE::TESBoundObject>(id);
            const auto keywords = food ? food->As<RE::BGSKeywordForm>() : nullptr;
            if (!keywords || !foods.insert(food).second) continue;
            keywords->AddKeyword(keyword);
        }
    }
    return batch && timer && ready && cooling && ingredients && loreKeyword && !foods.empty();
}

bool Cooking::Config::LoadStations(const CSimpleIniA& ini) {
    for (const auto entry : GetEntries(ini, "Stations")) {
        const std::string name(entry->first.pItem);
        const std::string_view amount(entry->second);
        std::uint32_t limit{};
        const auto parsed = std::from_chars(amount.data(), amount.data() + amount.size(), limit);
        if (parsed.ec != std::errc{} || parsed.ptr != amount.data() + amount.size() || limit == 0) {
            logger::error("Station limit for '{}' must be a positive integer.", name);
            return false;
        }
        const auto assign = [&](RE::TESForm* form) {
            if (form) {
                if (form->Is(RE::FormType::Furniture, RE::FormType::Misc)) {
                    stationLimits[form->As<RE::TESBoundObject>()] = limit;
                    return true;
                }
                if (const auto keyword = form->As<RE::BGSKeyword>()) {
                    keywordLimits[keyword] = limit;
                    return true;
                }
            }
            logger::error("Station '{}' must resolve to furniture, cookware or a keyword.", name);
            return false;
        };
        if (const auto group = PresetHelpers::formGroups.find(name); group != PresetHelpers::formGroups.end()) {
            for (const auto id : group->second)
                if (!assign(FormReader::GetFormByID(id))) return false;
        } else if (!assign(FormReader::GetFormFromString(name)))
            return false;
    }
    if (stationLimits.empty() && keywordLimits.empty()) {
        logger::error("Station configuration is missing or empty.");
        return false;
    }
    return true;
}

std::uint32_t Cooking::Config::GetStationLimit(RE::TESBoundObject* station) const {
    if (const auto found = stationLimits.find(station); found != stationLimits.end()) {
        return found->second;
    }
    if (const auto keywords = station->As<RE::BGSKeywordForm>()) {
        for (const auto keyword : keywords->GetKeywords()) {
            if (const auto found = keywordLimits.find(keyword); found != keywordLimits.end()) {
                return found->second;
            }
        }
    }
    return 0;
}