#include "QuickLoot.h"
#include <QuickLootAPI.h>
#include "Manager.h"
#include "NPC.h"

void Cooking::InstallQuickLoot() {
    using QuickLoot::API::QuickLootAPI;
    if (!QuickLootAPI::Init(SKSE::PluginDeclaration::GetSingleton()->GetName().data())) {
        return;
    }
    QuickLootAPI::RegisterModifyItemDataHandler([](QuickLoot::API::ModifyItemDataEvent* event) {
        if (!event->stack || event->stack->dropRef) {
            return;
        }
        const auto inventory = event->container.get();
        if (inventory && Manager::GetSingleton()->FindCookingStationForChest(inventory.get())) {
            NPC::ShowTheftHand(event->stack->entry, event->data, "stolen");
        }
    });
}