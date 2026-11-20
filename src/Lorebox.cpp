#include "Manager.h"


std::wstring Cooking::FormatTime(const float hours) {
    if (hours < 0.f) {
        return SKSE::stl::utf8_to_utf16(config.translations.Format(timeSecondsKey, 0)).value_or(L"");
    }

    constexpr auto minutesPerHour = std::chrono::minutes{std::chrono::hours{1}}.count();
    std::chrono::minutes remaining{std::lround(hours * minutesPerHour)};
    const auto days = std::chrono::duration_cast<std::chrono::days>(remaining);
    remaining -= days;
    const auto hoursPart = std::chrono::duration_cast<std::chrono::hours>(remaining);
    remaining -= hoursPart;

    std::string text;
    const auto append = [&text](const char* key, const auto count) {
        if (!text.empty()) {
            text += ' ';
        }
        text += config.translations.Format(key, count);
    };
    if (days.count()) {
        append(timeDaysKey, days.count());
    }
    if (hoursPart.count()) {
        append(timeHoursKey, hoursPart.count());
    }
    if (remaining.count() || text.empty()) {
        append(timeMinutesKey, remaining.count());
    }
    return SKSE::stl::utf8_to_utf16(text).value_or(L"");
}

std::wstring Cooking::Manager::BuildLore(const RE::FormID fake) const {
    const auto chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetChest(fake));
    if (!chest) return {};

    std::wstring timing;
    bool inactive = false;
    std::array<AoT_API::Progress, 1> progress;
    if (aot && aot->GetProgress(chest->GetFormID(), config.timer->GetFormID(), progress)) {
        const auto& p = progress.front();
        inactive = p.slope <= 0.f;
        if (std::isfinite(p.totalDuration)) {
            const auto now = RE::Calendar::GetSingleton()->GetHoursPassed();
            const auto elapsed = p.elapsed + (now - p.startTime) * p.slope;
            const auto percentage = std::lround(std::clamp(elapsed / p.totalDuration, 0.f, 1.f) * 100.f);
            const auto eta = p.slope == 0.f
                                 ? L"~"
                                 : FormatTime((p.slope > 0.f ? p.totalDuration - elapsed : -elapsed) / p.slope);
            timing = std::format(L" | {} ({}%)", eta, percentage);
        }
    }
    const auto a_changes = chest->GetInventoryChanges(true);
    if (!a_changes || !a_changes->entryList) {
        return {};
    }
    std::wstring text;
    for (const auto entry : *a_changes->entryList) {
        if (!entry || !entry->object || entry->countDelta <= 0 || !IsBatchOutput(entry->object)) {
            continue;
        }
        if (!text.empty()) text += std::format(L"<br><font color=\"{}\">-</font><br>", config.lorebox.separator);
        const auto name = SKSE::stl::utf8_to_utf16(entry->object->GetName()).value_or(L"");
        text += std::format(L"<font color=\"{}\">{}x {}{}</font>",
                            inactive ? config.lorebox.cooling : config.lorebox.cooking,
                            entry->countDelta, name, timing);
    }
    if (text.empty() || config.lorebox.heading.empty()) return text;
    return std::format(L"<b><font color=\"{}\">{}</font></b><br>{}",
                       config.lorebox.title, config.lorebox.heading, text);
}

extern "C" __declspec(dllexport) const wchar_t* OnDynamicTranslationRequest(const std::string_view key) {
    thread_local std::wstring text;
    text.clear();
    const auto storage = Cooking::Manager::GetSingleton()->Storage();
    if (!storage) return text.c_str();
    if (key == "IC_CheckFood") {
        if (const auto station = RE::CrosshairPickData::GetSingleton()->GetActiveTarget().get()) {
            const auto chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetChest(station->GetFormID()));
            if (chest && Cooking::HasPlayableContents(chest)) {
                const auto a_settings = Cooking::config.GetStationSettings(station->GetBaseObject());
                return Cooking::config.timedCooking.enabled.load() && a_settings && a_settings->limit
                           ? L""
                           : L"$IC_CheckFoodNoLimit";
            }
        }
        return L" ";
    }
    if (key == "IC_Slots") {
        if (const auto station = RE::CrosshairPickData::GetSingleton()->GetActiveTarget().get()) {
            if (const auto a_settings = Cooking::config.GetStationSettings(station->GetBaseObject());
                a_settings && a_settings->limit) {
                text = std::format(L"{}/{}", Cooking::CountBatches(station.get()), a_settings->limit);
            }
        }
        return text.c_str();
    }
    const auto ui = RE::UI::GetSingleton();
    RE::ItemList* list = nullptr;
    if (const auto container = ui->GetMenu<RE::ContainerMenu>()) {
        list = container->GetRuntimeData().itemList;
    } else if (const auto inventory = ui->GetMenu<RE::InventoryMenu>()) {
        list = inventory->GetRuntimeData().itemList;
    }
    if (list) {
        if (const auto selected = list->GetSelectedItem()) {
            if (const auto item = selected->data.objDesc->object) {
                text = Cooking::Manager::GetSingleton()->BuildLore(item->GetFormID());
            }
        }
    }
    return text.c_str();
}