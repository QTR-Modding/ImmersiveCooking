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
            LoadLoreboxColors(settings);
        } else {
            logger::error("Could not read Immersive Cooking settings.");
        }
    }

    const auto data = RE::TESDataHandler::GetSingleton();
    if (!std::filesystem::is_directory(presetsPath)) {
        logger::error("Cooking preset folder '{}' is missing.", presetsPath);
        return false;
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
    ingredients = data->LookupForm<RE::TESObjectMISC>(ingredientsID, pluginFile);
    if (!batch || !timer || !ready || !cooling || !ingredients) {
        return false;
    }

    WorkbenchKeywordsByName workbenchKeywordsByName;
    std::unordered_map<RE::BGSConstructibleObject*, RE::BGSKeyword*> recipeWorkbenchKeywords;
    for (const auto& file : clib_util::distribution::get_configs(presetsPath)) {
        CSimpleIniA ini;
        ini.SetUnicode();
        ini.SetMultiKey();
        if (ini.LoadFile(file.c_str()) < 0) {
            logger::error("Could not read cooking preset '{}'.", file);
            return false;
        }
        if (!LoadRecipes(ini, workbenchKeywordsByName, recipeWorkbenchKeywords) ||
            !LoadStations(ini, workbenchKeywordsByName)) {
            return false;
        }
    }
    if (recipes.empty()) {
        return false;
    }
    if (stations.empty() && keywordStations.empty()) {
        logger::error("Station configuration is missing or empty.");
        return false;
    }

    for (const auto speed : recipes | std::views::values) {
        speedKeywords.insert(speed);
    }

    LoadTranslations();
    loreKeyword = RE::BGSKeyword::CreateKeyword("LoreBox_ImmersiveCooking");
    if (!loreKeyword) {
        return false;
    }
    batch->As<RE::TESObjectMISC>()->AddKeyword(loreKeyword);
    for (const auto& [recipe, keyword] : recipeWorkbenchKeywords) {
        recipe->benchKeyword = keyword;
    }
    return true;
}

void Cooking::Config::LoadLoreboxColors(const CSimpleIniA& ini) {
    for (const auto [key, color] : std::array{
             std::pair{"TitleColor", &lorebox.title}, std::pair{"CookingColor", &lorebox.cooking},
             std::pair{"CoolingColor", &lorebox.cooling}, std::pair{"SeparatorColor", &lorebox.separator}}) {
        if (const auto value = ini.GetValue("Lorebox", key)) {
            *color = SKSE::stl::utf8_to_utf16(value).value_or(*color);
        }
    }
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
    const CSimpleIniA& ini, WorkbenchKeywordsByName& workbenchKeywordsByName,
    std::unordered_map<RE::BGSConstructibleObject*, RE::BGSKeyword*>& recipeWorkbenchKeywords) {
    for (const auto entry : GetEntries(ini, "CookingSpeeds")) {
        const auto name = entry->first.pItem;
        const auto forms = PresetHelpers::TXT_Helpers::LoadFormGroup(
            "Data/SKSE/Plugins/ImmersiveCooking/formGroups", name);
        if (!forms) {
            logger::error("Could not read cooking form group '{}'.", name);
            return false;
        }
        const std::string_view amount(entry->second);
        float speed{};
        const auto parsed = std::from_chars(amount.data(), amount.data() + amount.size(), speed);
        if (parsed.ec != std::errc{} || parsed.ptr != amount.data() + amount.size() || !std::isfinite(speed)) {
            logger::error("Cooking speed for '{}' must be a finite number.", name);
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
        const auto [found, inserted] = workbenchKeywordsByName.try_emplace(name);
        if (inserted) {
            found->second = RE::BGSKeyword::CreateKeyword(name);
        }
        for (const auto form : *forms) {
            const auto recipe = form->As<RE::BGSConstructibleObject>();
            if (!recipe || !recipe->createdItem || !recipe->createdItem->IsBoundObject()) {
                logger::error("Cooking form group '{}' must contain recipes with inventory outputs.", name);
                return false;
            }
            recipeWorkbenchKeywords[recipe] = found->second;
            recipes[recipe] = keyword;
        }
    }
    return true;
}

bool Cooking::Config::LoadStations(const CSimpleIniA& ini, const WorkbenchKeywordsByName& workbenchKeywordsByName) {
    for (const auto entry : GetEntries(ini, "Stations")) {
        const std::string name(entry->first.pItem);
        const auto fields = FormReader::split(entry->second, "|");
        if (fields.empty() || fields.size() > 2) {
            logger::error("Station '{}' must use capacity|workbench keywords.", name);
            return false;
        }
        const auto capacity = StringHelpers::trim(fields.front());
        StationSettings station;
        if (!capacity.empty()) {
            const auto end = capacity.data() + capacity.size();
            const auto parsed = std::from_chars(capacity.data(), end, station.limit);
            if (parsed.ec != std::errc{} || parsed.ptr != end) {
                logger::error("Station limit for '{}' must be a non-negative integer.", name);
                return false;
            }
        }
        if (fields.size() == 2) {
            for (const auto& value : FormReader::split(fields.back(), ",")) {
                if (const auto keyword = workbenchKeywordsByName.find(StringHelpers::trim(value));
                    keyword != workbenchKeywordsByName.end()) {
                    station.workbenchKeywords.push_back(keyword->second);
                }
            }
        }
        const auto update = [&](auto& settings, const auto key) {
            if (fields.size() == 1) {
                settings[key].limit = station.limit;
            } else if (!capacity.empty()) {
                settings[key] = station;
            } else if (const auto found = settings.find(key); found != settings.end()) {
                auto& keywords = found->second.workbenchKeywords;
                for (const auto keyword : station.workbenchKeywords) {
                    if (!std::ranges::contains(keywords, keyword)) {
                        keywords.push_back(keyword);
                    }
                }
            }
        };
        const auto assign = [&](RE::TESForm* form) {
            if (form) {
                if (form->Is(RE::FormType::Furniture, RE::FormType::Misc)) {
                    update(stations, form->As<RE::TESBoundObject>());
                    return true;
                }
                if (const auto keyword = form->As<RE::BGSKeyword>()) {
                    update(keywordStations, keyword);
                    return true;
                }
            }
            logger::error("Station '{}' must resolve to furniture, cookware or a keyword.", name);
            return false;
        };
        if (const auto forms = PresetHelpers::TXT_Helpers::LoadFormGroup(
            "Data/SKSE/Plugins/Containerize/formGroups", name)) {
            for (const auto form : *forms) {
                if (!assign(form)) {
                    return false;
                }
            }
        } else if (!assign(FormReader::GetFormFromString(name))) {
            return false;
        }
    }
    return true;
}

const Cooking::StationSettings* Cooking::Config::GetStationSettings(RE::TESBoundObject* station) const {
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

void Cooking::Config::AddRecipeKeywordsToStation(RE::TESFurniture* furniture, const StationSettings& settings,
                                                 const bool sharedMenu) {
    if (!sharedMenu && furnitureWithRecipes.contains(furniture)) {
        return;
    }
    if (sharedMenu) {
        if (last_portable_kws && *last_portable_kws == settings.workbenchKeywords) {
            return;
        }
        if (last_portable_kws && !last_portable_kws->empty()) {
            furniture->RemoveKeywords(*last_portable_kws);
        }
        last_portable_kws = &settings.workbenchKeywords;
    }
    if (!settings.workbenchKeywords.empty()) {
        furniture->AddKeywords(settings.workbenchKeywords);
        if (!sharedMenu) {
            furnitureWithRecipes.insert(furniture);
        }
    }
}