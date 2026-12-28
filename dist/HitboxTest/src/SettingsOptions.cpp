#include "SettingsOptions.h"

namespace {

SettingsOption MakeTypeOption(const char* label, HitboxType& type) {
    return { label, &type.alpha, 0, 100, 5, " %", &type.depthTest, &type.fillAlpha };
}

} // namespace

std::vector<SettingsOption> ListOptions(Settings& settings) {
    return {
        { "Distance",       &settings.distance,      1, 300, 1, " m" },
        { "Sphere density", &settings.sphereDensity, 1, 10,  1, "" },
        { "Box density",    &settings.boxDensity,    0, 10,  1, "" },
        MakeTypeOption("Peds",             settings.peds),
        MakeTypeOption("Vehicles",         settings.vehicles),
        MakeTypeOption("Objects",          settings.objects),
        MakeTypeOption("Heads",            settings.heads),
        MakeTypeOption("Fuel tanks",       settings.fuelTanks),
        MakeTypeOption("Mission areas",    settings.missionAreas),
        MakeTypeOption("Race checkpoints", settings.raceCheckpoints),
        MakeTypeOption("Entrances",        settings.entrances),
        MakeTypeOption("Graffiti",         settings.graffiti),
        MakeTypeOption("World",            settings.world),
    };
}
