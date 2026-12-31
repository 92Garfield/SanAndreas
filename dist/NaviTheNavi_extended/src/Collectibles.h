#pragma once

#include "Settings.h"

#include <CVector.h>

#include <array>
#include <vector>

struct Collectible {
    CollectibleType type;
    CVector position;
};

// What is still to be collected, read from the running game. Only the types that are switched on.
std::vector<Collectible> ListRemaining(const Settings& settings);

// The number left of every type, also of those that are switched off.
std::array<int, TYPE_COUNT> CountRemaining();
