#pragma once

#include <plugin.h>
#include <CRGBA.h>

// How one kind of hitbox is drawn.
struct HitboxType {
    CRGBA colour;
    int   alpha     = 100;   // of the lines, percent
    bool  depthTest = false; // false: x-ray, visible through everything. true: hidden behind closer things
    int   fillAlpha = 0;     // of the surfaces, percent

    bool IsShown() const { return alpha > 0 || fillAlpha > 0; }
};

// Everything the player can change in the menu, with its default.
struct Settings {
    int distance      = 40; // metres from the player
    int sphereDensity = 1;  // rings per axis
    int boxDensity    = 0;  // rings per axis, 0: outline only

    HitboxType peds            { CRGBA(255, 60, 60, 255) };
    HitboxType vehicles        { CRGBA(60, 255, 90, 255) };
    HitboxType objects         { CRGBA(255, 220, 40, 255) };
    HitboxType heads           { CRGBA(255, 60, 255, 255) };
    HitboxType fuelTanks       { CRGBA(60, 255, 255, 255) };
    HitboxType missionAreas    { CRGBA(70, 130, 255, 255) };
    HitboxType raceCheckpoints { CRGBA(255, 140, 30, 255) };
    HitboxType entrances       { CRGBA(255, 255, 255, 255) };
    HitboxType graffiti        { CRGBA(170, 90, 255, 255) };
    HitboxType world           { CRGBA(255, 170, 200, 255), 100, true }; // x-ray would show every wall behind this one
};
