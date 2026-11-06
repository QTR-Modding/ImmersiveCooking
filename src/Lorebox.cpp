#include "Jobs.h"

namespace Cooking {
    std::wstring Jobs::BuildLore(const RE::FormID fake) const {
        RE::NiPointer<RE::TESObjectREFR> chest;
        {
            std::shared_lock lock(mutex);
            const auto job = jobs.find(fake);
            if (job == jobs.end()) return {};
            chest = job->second.chest.get();
        }
        if (!chest) return {};

        std::wstring text;
        for (const auto& [item, count] : chest->GetInventoryCounts()) {
            if (count <= 0 || item == config.batch || item == config.timer || item == config.ready) continue;
            if (!text.empty()) text += L"<br>";
            const auto name = SKSE::stl::utf8_to_utf16(item->GetName()).value_or(L"");
            text += std::format(L"{}x {}", count, name);
        }
        if (text.empty()) return {};

        std::array<AoTAPI::Progress, 1> progress;
        if (aot && aot->GetProgress(chest->GetFormID(), config.timer->GetFormID(), progress)) {
            const auto& p = progress.front();
            if (std::isfinite(p.totalDuration)) {
                const auto now = RE::Calendar::GetSingleton()->GetHoursPassed();
                const auto elapsed = p.elapsed + (now - p.startTime) * p.slope;
                const auto percentage = std::lround(std::clamp(elapsed / p.totalDuration, 0.f, 1.f) * 100.f);
                if (p.slope == 0.f) {
                    text += std::format(L"<br>Paused ({}%)", percentage);
                } else {
                    const auto remaining = (p.slope > 0.f ? p.totalDuration - elapsed : -elapsed) / p.slope;
                    const auto minutes = std::lround(std::max(0.f, remaining) * 60.f);
                    text += std::format(L"<br>{}m ({}%)", minutes, percentage);
                }
            }
        }
        return text;
    }
}

extern "C" __declspec(dllexport) const wchar_t* OnDynamicTranslationRequest(std::string_view) {
    thread_local std::wstring text;
    text.clear();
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
                text = Cooking::Jobs::Get().BuildLore(item->GetFormID());
            }
        }
    }
    return text.c_str();
}
