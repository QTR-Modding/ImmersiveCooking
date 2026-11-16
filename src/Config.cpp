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

void Cooking::Config::SetFeature(FeatureToggle& toggle, const bool enabled) {
    toggle.enabled.store(enabled);
    CSimpleIniA ini;
    ini.SetUnicode();
    if (std::filesystem::exists(settingsPath) && ini.LoadFile(settingsPath) < 0) {
        logger::error("Could not read Immersive Cooking settings.");
        return;
    }
    if (ini.SetBoolValue("Features", toggle.key, enabled) < 0 || ini.SaveFile(settingsPath) < 0) {
        logger::error("Could not save Immersive Cooking settings.");
    }
}

bool Cooking::Config::Load() {
    CSimpleIniA settings;
    settings.SetUnicode();
    if (std::filesystem::exists(settingsPath)) {
        if (settings.LoadFile(settingsPath) >= 0) {
            for (const auto member : featureToggles) {
                auto& toggle = this->*member;
                toggle.enabled.store(settings.GetBoolValue("Features", toggle.key, toggle.defaultEnabled));
            }
        } else {
            logger::error("Could not read Immersive Cooking settings.");
        }
    }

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
    for (const auto [key, color] : std::array{
             std::pair{"TitleColor", &lorebox.title}, std::pair{"CookingColor", &lorebox.cooking},
             std::pair{"CoolingColor", &lorebox.cooling}, std::pair{"SeparatorColor", &lorebox.separator}}) {
        CSimpleIniA::TNamesDepend values;
        if (ini.GetAllValues("Lorebox", key, values)) {
            values.sort(CSimpleIniA::Entry::LoadOrder());
            *color = SKSE::stl::utf8_to_utf16(values.back().pItem).value_or(*color);
        }
    }
    LoadTranslations();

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
    PresetHelpers::TXT_Helpers::GatherForms("Data/SKSE/Plugins/ImmersiveCooking/formGroups");
    std::unordered_map<RE::BGSConstructibleObject*, RE::BGSKeyword*> workbenchKeywords;
    if (!batch || !timer || !ready || !cooling || !ingredients || !loreKeyword ||
        !LoadRecipes(ini, workbenchKeywords) || !LoadStations(ini)) {
        return false;
    }
    for (const auto& [recipe, keyword] : workbenchKeywords) {
        recipe->benchKeyword = keyword;
    }
    for (const auto furniture : data->GetFormArray<RE::TESFurniture>()) {
        if (furniture) {
            ApplyRecipes(furniture, furniture);
        }
    }
    return true;
}

void Cooking::Config::LoadTranslations() {
    constexpr auto path = "Data/Interface/Translations/ImmersiveCooking_{}.txt";
    const auto reportError = [](std::string_view error) { logger::warn("{}", error); };
    clib_utilsQTR::Translator english({}, reportError);
    english.Load(std::format(path, "ENGLISH"));

    clib_utilsQTR::Translator::Table defaults;
    for (const auto key : {batchHeadingKey, batchNameKey, stationFullKey, storageUnavailableKey, settingsLabelKey,
                           timeDaysKey, timeHoursKey, timeMinutesKey, timeSecondsKey}) {
        defaults.emplace(key, english.Get(key));
    }
    for (const auto member : featureToggles) {
        const auto key = (this->*member).labelKey;
        defaults.emplace(key, english.Get(key));
    }
    translations = clib_utilsQTR::Translator(std::move(defaults), reportError);

    const auto setting = RE::GetINISetting("sLanguage:General");
    const auto language = setting ? setting->GetString() : nullptr;
    if (language && *language && std::string_view(language) != "ENGLISH") {
        const auto languageFile = std::format(path, language);
        if (std::filesystem::is_regular_file(languageFile)) {
            translations.Load(languageFile);
        }
    }

    const auto heading = translations.Get(batchHeadingKey);
    if (heading != batchHeadingKey) {
        lorebox.heading = SKSE::stl::utf8_to_utf16(heading).value_or(L"");
    }
}

bool Cooking::Config::LoadRecipes(
    const CSimpleIniA& ini,
    std::unordered_map<RE::BGSConstructibleObject*, RE::BGSKeyword*>& workbenchKeywords) {
    for (const auto entry : GetEntries(ini, "CookingSpeeds")) {
        const auto group = PresetHelpers::formGroups.find(entry->first.pItem);
        if (group == PresetHelpers::formGroups.end()) {
            logger::error("Cooking form group '{}' does not exist.", entry->first.pItem);
            return false;
        }
        const std::string_view amount(entry->second);
        float speed{};
        const auto parsed = std::from_chars(amount.data(), amount.data() + amount.size(), speed);
        if (parsed.ec != std::errc{} || parsed.ptr != amount.data() + amount.size() || !std::isfinite(speed)) {
            logger::error("Cooking speed for '{}' must be a finite number.", entry->first.pItem);
            return false;
        }
        auto editorID = std::format("AoT_NKW_{}", speed == 0.f ? 0.f : speed);
        std::ranges::replace(editorID, '.', '_');
        clib_util::string::replace_all(editorID, "-", "minus_");
        clib_util::string::replace_all(editorID, "+", "plus_");
        const auto keyword = RE::TESForm::LookupByEditorID<RE::BGSKeyword>(editorID);
        if (!keyword) {
            logger::error("Cooking keyword '{}' does not exist.", editorID);
            return false;
        }
        const auto [found, inserted] = recipeGroups.try_emplace(entry->first.pItem);
        if (inserted) {
            found->second = RE::BGSKeyword::CreateKeyword(entry->first.pItem);
        }
        for (const auto id : group->second) {
            const auto form = FormReader::GetFormByID(id);
            if (!form) {
                continue;
            }
            const auto recipe = form->As<RE::BGSConstructibleObject>();
            if (!recipe || !recipe->createdItem || !recipe->createdItem->IsBoundObject()) {
                logger::error("Cooking group '{}' must contain recipes with inventory outputs.", entry->first.pItem);
                return false;
            }
            workbenchKeywords[recipe] = found->second;
            recipes[recipe] = keyword;
        }
    }
    return !recipes.empty();
}

bool Cooking::Config::LoadStations(const CSimpleIniA& ini) {
    for (const auto entry : GetEntries(ini, "Stations")) {
        const std::string name(entry->first.pItem);
        const auto fields = FormReader::split(entry->second, "|");
        if (fields.empty() || fields.size() > 2) {
            logger::error("Station '{}' must use capacity|recipe groups.", name);
            return false;
        }
        const auto capacity = StringHelpers::trim(fields.front());
        const std::string_view amount(capacity);
        Station station;
        auto& limit = station.limit;
        const auto parsed = std::from_chars(amount.data(), amount.data() + amount.size(), limit);
        if (parsed.ec != std::errc{} || parsed.ptr != amount.data() + amount.size() || limit == 0) {
            logger::error("Station limit for '{}' must be a positive integer.", name);
            return false;
        }
        if (fields.size() == 2) {
            if (!StringHelpers::trim(fields.back()).empty()) {
                for (const auto& value : FormReader::split(fields.back(), ",")) {
                    const auto group = recipeGroups.find(StringHelpers::trim(value));
                    if (group == recipeGroups.end()) {
                        logger::error("Station '{}' uses unknown recipe group '{}'.", name, value);
                        return false;
                    }
                    station.recipes.push_back(group->second);
                }
            }
        }
        const auto assign = [&](RE::TESForm* form) {
            if (form) {
                if (form->Is(RE::FormType::Furniture, RE::FormType::Misc)) {
                    stations[form->As<RE::TESBoundObject>()] = station;
                    return true;
                }
                if (const auto keyword = form->As<RE::BGSKeyword>()) {
                    keywordStations[keyword] = station;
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
    if (stations.empty() && keywordStations.empty()) {
        logger::error("Station configuration is missing or empty.");
        return false;
    }
    return true;
}

const Cooking::Station* Cooking::Config::GetStation(RE::TESBoundObject* station) const {
    if (const auto found = stations.find(station); found != stations.end()) {
        return &found->second;
    }
    if (const auto keywords = station->As<RE::BGSKeywordForm>()) {
        for (const auto keyword : keywords->GetKeywords()) {
            if (const auto found = keywordStations.find(keyword); found != keywordStations.end()) {
                return &found->second;
            }
        }
    }
    return nullptr;
}

std::uint32_t Cooking::Config::GetStationLimit(RE::TESBoundObject* station) const {
    const auto configured = GetStation(station);
    return configured ? configured->limit : 0;
}

void Cooking::Config::ApplyRecipes(RE::TESFurniture* furniture, RE::TESBoundObject* station) const {
    const auto configured = GetStation(station);
    if (!configured) {
        return;
    }
    for (const auto& keyword : recipeGroups | std::views::values) {
        furniture->RemoveKeyword(keyword);
    }
    for (const auto keyword : configured->recipes) {
        furniture->AddKeyword(keyword);
    }
}