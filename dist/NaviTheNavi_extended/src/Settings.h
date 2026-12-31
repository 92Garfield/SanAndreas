#pragma once

#include <CRGBA.h>

#include <array>

enum class CollectibleType { Tag, Snapshot, Horseshoe, Oyster, StuntJump };
constexpr int TYPE_COUNT = 5;

struct TypeLook {
    const char* label; // also the name in the settings file
    CRGBA colour;
    int corners;       // of the marker's shape
    float turn;        // of the marker's shape, in degrees. At 0, one corner points up
};

inline const std::array<TypeLook, TYPE_COUNT> TYPE_LOOKS{ {
    { "Tags",        CRGBA( 90, 220,  90, 255), 12,   0.0f },
    { "Snapshots",   CRGBA( 90, 190, 255, 255),  4,  45.0f },
    { "Horseshoes",  CRGBA(255, 215,  60, 255),  4,   0.0f },
    { "Oysters",     CRGBA(255, 150, 220, 255),  3,   0.0f },
    { "Stunt jumps", CRGBA(255, 130,  50, 255),  3, 180.0f },
} };

// What the route can lead to by itself.
enum class AutoTarget { Mission, Taxi, Collectible };
constexpr int AUTO_COUNT = 3;

inline constexpr std::array<const char*, AUTO_COUNT> AUTO_NAMES{ "Mission", "Taxi", "Collectible" }; // in the settings file

struct Settings {
    std::array<bool, TYPE_COUNT> isShown{ true, true, true, true, true }; // same order as CollectibleType
    std::array<bool, AUTO_COUNT> isAuto{};                                // same order as AutoTarget

    bool hasCompanion = true;

    bool IsShown(CollectibleType type) const { return isShown[static_cast<int>(type)]; }
    bool IsAuto(AutoTarget target) const { return isAuto[static_cast<int>(target)]; }
};
