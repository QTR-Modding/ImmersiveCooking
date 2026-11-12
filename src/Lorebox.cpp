#include "Manager.h"


std::wstring Cooking::FormatTime(const float hours) {
    if (hours < 0.f) return L"0s";
    constexpr auto minutesPerHour = std::chrono::minutes{std::chrono::hours{1}}.count();
    std::chrono::minutes remaining{std::lround(hours * minutesPerHour)};
    const auto days = std::chrono::duration_cast<std::chrono::days>(remaining);
    remaining -= days;
    const auto hoursPart = std::chrono::duration_cast<std::chrono::hours>(remaining);
    remaining -= hoursPart;
    std::wstring text;
    if (days.count()) text = std::format(L"{}d", days.count());
    if (hoursPart.count()) text += std::format(L"{}{}h", text.empty() ? L"" : L" ", hoursPart.count());
    if (remaining.count() || text.empty())
        text += std::format(L"{}{}m", text.empty() ? L"" : L" ", remaining.count());
    return text;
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
    std::wstring text;
    for (const auto& [item, count] : chest->GetInventoryCounts()) {
        if (count <= 0 || item == config.batch || item == config.timer || item == config.ready || item == config.cooling ||
            IsIngredientContainer(item))
            continue;
        if (!text.empty()) text += std::format(L"<br><font color=\"{}\">-</font><br>", config.lorebox.separator);
        const auto name = SKSE::stl::utf8_to_utf16(item->GetName()).value_or(L"");
        text += std::format(L"<font color=\"{}\">{}x {}{}</font>", inactive ? config.lorebox.cooling : config.lorebox.cooking,
                            count, name, timing);
    }
    if (text.empty()) return {};
    return std::format(L"<b><font color=\"{}\">Cooking Takes Time</font></b><br>{}", config.lorebox.title, text);
}

extern "C" __declspec(dllexport) const wchar_t* OnDynamicTranslationRequest(const std::string_view key) {
    thread_local std::wstring text;
    text.clear();
    const auto storage = Cooking::Manager::GetSingleton()->Storage();
    if (!storage) return text.c_str();
    if (key == "CookingTakesTimeCheckFood") {
        if (const auto station = RE::CrosshairPickData::GetSingleton()->GetActiveTarget().get()) {
            const auto chest = RE::TESForm::LookupByID<RE::TESObjectREFR>(storage->GetChest(station->GetFormID()));
            const auto changes = chest ? chest->GetInventoryChanges(true) : nullptr;
            if (changes && changes->entryList) {
                for (const auto entry : *changes->entryList) {
                    if (entry && entry->object && entry->countDelta > 0 && entry->object->GetPlayable()) {
                        return Cooking::config.timedCooking.load() ? L"" : L"$CookingTakesTimeCheckFoodNoLimit";
                    }
                }
            }
        }
        return L" ";
    }
    if (key == "CookingTakesTimeSlots") {
        if (const auto station = RE::CrosshairPickData::GetSingleton()->GetActiveTarget().get()) {
            if (const auto limit = Cooking::config.GetStationLimit(station->GetBaseObject())) {
                text = std::format(L"{}/{}", Cooking::CountBatches(station.get()), limit);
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