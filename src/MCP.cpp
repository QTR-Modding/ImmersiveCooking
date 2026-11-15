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
    for (const auto member : Config::featureToggles) {
        auto& toggle = config.*member;
        bool enabled = toggle.enabled.load();
        if (ImGuiMCP::Checkbox(toggle.label, &enabled)) {
            Config::SetFeature(toggle, enabled);
        }
    }
}
