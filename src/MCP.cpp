#include "MCP.h"
#include "Config.h"
#include "SKSEMCP/SKSEMenuFramework.hpp"

void Cooking::MCP::Register() {
    if (SKSEMenuFramework::IsInstalled()) {
        SKSEMenuFramework::SetSection("Immersive Cooking");
        SKSEMenuFramework::AddSectionItem(std::string(config.translations.Get(settingsLabelKey)), DrawSettings);
    }
}

void __stdcall Cooking::MCP::DrawSettings() {
    for (const auto member : Config::featureToggles) {
        auto& toggle = config.*member;
        bool enabled = toggle.enabled.load();
        ImGuiMCP::PushID(toggle.key);
        if (ImGuiMCP::Checkbox(config.translations.Get(toggle.labelKey).data(), &enabled)) {
            Config::SetFeature(toggle, enabled);
        }
        ImGuiMCP::PopID();
    }
}