#pragma once

#include <plugin.h>
#include <CVector.h>

#include <vector>

// A box that a mission or race script tests the player's position against.
struct ScriptArea {
    CVector min, max;
    bool hasHeight; // false for 2D checks
    unsigned lastTested;
};

// Script areas exist only as parameters of script commands, so this hooks
// those commands and notes the areas down as they are tested.
class ScriptAreaTracker {
public:
    ScriptAreaTracker() = default;
    ScriptAreaTracker(const ScriptAreaTracker&) = delete;
    ScriptAreaTracker& operator=(const ScriptAreaTracker&) = delete;

    // Call once the game has started. Only one tracker can be installed.
    void InstallHooks();

    // Takes two opposite corners in any order.
    void Remember(const CVector& a, const CVector& b, bool hasHeight);

    // Call every frame, also while nothing is drawn, so the list stays short.
    void ForgetOld();
    void Clear() { m_areas.clear(); }

    const std::vector<ScriptArea>& GetAreas() const { return m_areas; }

private:
    std::vector<ScriptArea> m_areas;
};
