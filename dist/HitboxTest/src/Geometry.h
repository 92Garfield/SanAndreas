#pragma once

#include <plugin.h>
#include <CVector.h>

inline bool IsNear(const CVector& a, const CVector& b, float distance) {
    const CVector delta = a - b;
    return delta.x * delta.x + delta.y * delta.y + delta.z * delta.z <= distance * distance;
}

// Corner i (0-7) takes its x, y and z from the maximum when bit 0, 1 or 2 of i is set.
inline CVector BoxCorner(const CVector& min, const CVector& max, int i) {
    return CVector(i & 1 ? max.x : min.x, i & 2 ? max.y : min.y, i & 4 ? max.z : min.z);
}
