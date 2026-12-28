#pragma once

#include "Settings.h"

#include <vector>

// One setting the player can change. The label is also its name in the settings file.
struct SettingsOption {
    const char* label;
    int* value;
    int min, max, step;
    const char* unit;
    // Only for hitbox types. The fill has the same range and step as the value.
    bool* depthTest = nullptr;
    int* fill       = nullptr;
};

// The single list behind both the menu and the settings file.
std::vector<SettingsOption> ListOptions(Settings& settings);
