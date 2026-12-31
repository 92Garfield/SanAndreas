#pragma once

#include "Collectibles.h"
#include "Settings.h"

#include <CVector.h>

#include <vector>

struct tRadarTrace;

// A place the route can lead to by itself.
struct RouteTarget {
    unsigned id; // of its blip, 0 for a collectible
    CVector position;
};

// Different for every blip the game creates, never 0.
unsigned GetBlipId(const tRadarTrace& trace);

// The targets of all automatic options that are switched on. Takes the collectibles that are visible on the map.
std::vector<RouteTarget> ListAutoTargets(const Settings& settings, const std::vector<Collectible>& shown);
