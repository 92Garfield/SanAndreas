#include "ScriptAreaTracker.h"

#include "Geometry.h"

#include <common.h>
#include <CPools.h>
#include <CTheScripts.h>
#include <CTimer.h>

#include <algorithm>

namespace {

constexpr float    MAX_AREA_SIZE    = 50.0f; // bigger script areas are zones, not markers
constexpr unsigned AREA_LIFETIME_MS = 1000;  // forget an area when scripts stop testing it

// The game calls the hooks as plain functions, so they need to find the tracker.
ScriptAreaTracker* tracker = nullptr;
SafetyHookInline locateCharHook, locateCarHook, charInAreaHook;

float ScriptFloat(int index) { return reinterpret_cast<const float&>(ScriptParams[index]); }

bool IsPlayerPed(int handle) {
    CPed* player = FindPlayerPed();
    return player && CPools::GetPed(handle) == player;
}

bool IsPlayerVehicle(int handle) {
    CVehicle* vehicle = FindPlayerVehicle(-1, false);
    return vehicle && CPools::GetVehicle(handle) == vehicle;
}

// Parameters after the entity: centre x, y(, z), then half size x, y(, z).
void RememberLocate(bool is3D) {
    const CVector centre(ScriptFloat(1), ScriptFloat(2), is3D ? ScriptFloat(3) : 0.0f);
    const CVector half(ScriptFloat(is3D ? 4 : 3), ScriptFloat(is3D ? 5 : 4), is3D ? ScriptFloat(6) : 0.0f);
    tracker->Remember(centre - half, centre + half, is3D);
}

// Parameters after the entity: two opposite corners.
void RememberCorners(bool is3D) {
    if (is3D)
        tracker->Remember(CVector(ScriptFloat(1), ScriptFloat(2), ScriptFloat(3)),
                          CVector(ScriptFloat(4), ScriptFloat(5), ScriptFloat(6)), true);
    else
        tracker->Remember(CVector(ScriptFloat(1), ScriptFloat(2), 0.0f),
                          CVector(ScriptFloat(3), ScriptFloat(4), 0.0f), false);
}

// The hooks run the original command first and then only read its parameters.
// __fastcall with an unused second parameter matches the game's __thiscall.
void __fastcall OnLocateChar(CRunningScript* script, void*, int command) {
    locateCharHook.thiscall<void>(script, command);
    if (IsPlayerPed(ScriptParams[0])) RememberLocate(command >= 0xFE && command <= 0x103);
}

void __fastcall OnLocateCar(CRunningScript* script, void*, int command) {
    locateCarHook.thiscall<void>(script, command);
    if (IsPlayerVehicle(ScriptParams[0])) RememberLocate(command == 0x1AF || command == 0x1B0);
}

void __fastcall OnCharInArea(CRunningScript* script, void*, int command) {
    charInAreaHook.thiscall<void>(script, command);
    if (IsPlayerPed(ScriptParams[0])) RememberCorners(command == 0xA4 || (command >= 0x1A6 && command <= 0x1AA));
}

} // namespace

void ScriptAreaTracker::InstallHooks() {
    if (tracker) return;
    tracker = this; // before the hooks, which use it

    const auto install = [](unsigned address, auto* callback) {
        return safetyhook::create_inline(reinterpret_cast<void*>(address), reinterpret_cast<void*>(callback));
    };
    locateCharHook = install(0x486D80, &OnLocateChar); // CRunningScript::LocateCharCommand
    locateCarHook  = install(0x487A20, &OnLocateCar);  // CRunningScript::LocateCarCommand
    charInAreaHook = install(0x488B50, &OnCharInArea); // CRunningScript::CharInAreaCheckCommand
}

void ScriptAreaTracker::Remember(const CVector& a, const CVector& b, bool hasHeight) {
    const CVector min(std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z));
    const CVector max(std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z));
    if (max.x - min.x > MAX_AREA_SIZE || max.y - min.y > MAX_AREA_SIZE || max.z - min.z > MAX_AREA_SIZE) return;

    const unsigned now = CTimer::m_snTimeInMilliseconds;
    for (ScriptArea& area : m_areas) {
        if (area.hasHeight == hasHeight && IsNear(area.min, min, 0.01f) && IsNear(area.max, max, 0.01f)) {
            area.lastTested = now;
            return;
        }
    }
    m_areas.push_back({ min, max, hasHeight, now });
}

void ScriptAreaTracker::ForgetOld() {
    const unsigned now = CTimer::m_snTimeInMilliseconds;
    // Unsigned difference: also drops everything when the clock jumps back after loading a save.
    std::erase_if(m_areas, [now](const ScriptArea& area) { return now - area.lastTested > AREA_LIFETIME_MS; });
}
