#include "MCP.h"
#include "Config.h"
#include "SKSEMCP/SKSEMenuFramework.hpp"

void Cooking::MCP::Register() {
    if (SKSEMenuFramework::IsInstalled()) {
        SKSEMenuFramework::SetSection("Immersive Cooking");
        SKSEMenuFramework::AddSectionItem("Settings", DrawSettings);
    }
}

void __stdcall Cooking::MCP::DrawSettings() {
    bool enabled = config.timedCooking.load();
    if (ImGuiMCP::Checkbox("Cooking Takes Time", &enabled)) {
        config.SetTimedCooking(enabled);
    }
    enabled = config.npcCooking.load();
    if (ImGuiMCP::Checkbox("NPCs Make Meals", &enabled)) {
        config.SetNPCCooking(enabled);
    }
    enabled = config.npcsKeepCollectedFood.load();
    if (ImGuiMCP::Checkbox("NPCs Keep Collected Food", &enabled)) {
        config.SetNPCsKeepCollectedFood(enabled);
    }
    enabled = config.portableCooking.load();
    if (ImGuiMCP::Checkbox("Portable Cooking", &enabled)) {
        config.SetPortableCooking(enabled);
    }
}
