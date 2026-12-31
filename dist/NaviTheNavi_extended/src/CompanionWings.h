#pragma once

#include <CVector.h>

// Where the companion is and how it is turned. The directions have length 1.
struct Pose {
    CVector position, right, forward, up;
    float size = 1.0f;
    float flap = 0; // from -1, wings down, to 1, wings up
    CVector colour; // of its light, from 0 to 255
};

// Draws the firefly's four wings. Call while the game draws its effects.
void DrawWings(const Pose& pose);
