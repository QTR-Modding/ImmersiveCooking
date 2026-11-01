#include "Jobs.h"
#undef GetObject
namespace {
    template <class Menu>
    RE::FormID SelectedFake() {
        const auto menu = RE::UI::GetSingleton()->GetMenu<Menu>();
        if (!menu) return 0;
        const auto list = menu->GetRuntimeData().itemList;
        const auto selected = list ? list->GetSelectedItem() : nullptr;
        const auto object = selected && selected->data.objDesc ? selected->data.objDesc->GetObject() : nullptr;
        return object ? object->GetFormID() : 0;
    }
    std::wstring Widen(const char* text) {
        if (!text || !*text) return {};
        const auto size = MultiByteToWideChar(CP_UTF8, 0, text, -1, nullptr, 0);
        std::wstring result(size, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, text, -1, result.data(), size);
        result.pop_back();
        return result;
    }
}
namespace Cooking {
    std::wstring Jobs::Describe(RE::FormID fake) const {
        Job job;
        {
            std::shared_lock lock(mutex);
            const auto found = jobs.find(fake);
            if (found == jobs.end()) return {};
            job = found->second;
        }
        const auto chest = job.chest.get();
        if (!chest) return {};
        std::wstring text = L"<b>Cooking</b>";
        for (const auto& [item, entry] : chest->GetInventory()) {
            if (entry.first <= 0 || item == config.batch || item == config.timer || item == config.ready ||
                item == config.heat)
                continue;
            text += std::format(L"<br>{} x {}", entry.first, Widen(item->GetName()));
        }
        std::optional<AoTAPI::InstanceInfo> info;
        if (time)
            time->VisitInstances(chest->GetFormID(), config.timer->GetFormID(), &info,
                                 [](const AoTAPI::InstanceInfo* value, void* target) {
                                     *static_cast<std::optional<AoTAPI::InstanceInfo>*>(target) = *value;
                                 });
        if (info && info->remainingHours >= 0) {
            const auto minutes = std::max(0, static_cast<int>(std::ceil(info->remainingHours * 60.f)));
            text += std::format(L"<br>{} game minutes remaining", minutes);
        } else
            text += L"<br>Waiting for cooking conditions";
        return text;
    }
    extern "C" __declspec(dllexport) const wchar_t* OnDynamicTranslationRequest(std::string_view) {
        static thread_local std::wstring text;
        auto fake = SelectedFake<RE::ContainerMenu>();
        if (!fake) fake = SelectedFake<RE::InventoryMenu>();
        text = Jobs::Get().Describe(fake);
        return text.c_str();
    }
}
