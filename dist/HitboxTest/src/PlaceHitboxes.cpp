#include "PlaceHitboxes.h"

#include "Geometry.h"

#include <CCheckpoints.h>
#include <CClock.h>
#include <CEntryExitManager.h>
#include <CGame.h>
#include <CTagManager.h>

#include <algorithm>
#include <cmath>

namespace {

// Values the game itself uses for these checks.
constexpr float SPRAY_RADIUS     = 0.5f; // spray can radius in weapon.dat
constexpr float ENTRANCE_Z_RANGE = 1.0f;

constexpr int   MAX_CHECKPOINTS      = 32;
constexpr float CHECKPOINT_TOLERANCE = 2.0f;

bool IsRaceCheckpoint(const ScriptArea& area) {
    const CVector middle = (area.min + area.max) * 0.5f;
    for (int i = 0; i < MAX_CHECKPOINTS; ++i) {
        const CCheckpoint& checkpoint = CCheckpoints::m_aCheckPtArray[i];
        if (!checkpoint.m_bIsUsed) continue;
        const float x = checkpoint.m_vecPosition.x - middle.x, y = checkpoint.m_vecPosition.y - middle.y;
        if (x * x + y * y <= CHECKPOINT_TOLERANCE * CHECKPOINT_TOLERANCE) return true;
    }
    return false;
}

} // namespace

void PlaceHitboxes::Add(const CVector& centre) {
    if (m_settings.entrances.alpha > 0) AddEntrances(centre);
    if (m_settings.graffiti.alpha > 0) AddGraffiti(centre);
    AddScriptAreas(centre);
}

// The yellow building markers. Same visibility rules as the game's marker.
void PlaceHitboxes::AddEntrances(const CVector& centre) {
    auto* pool = CEntryExitManager::mp_poolEntryExits;
    if (!pool) return;
    for (int i = 0; i < pool->m_nSize; ++i) {
        const CEntryExit* entrance = pool->GetAt(i);
        if (!entrance || !entrance->m_nFlags.bEnableAccess) continue;
        const bool isInCurrentArea = entrance->m_nArea == CGame::currArea;
        if (entrance->m_pLink ? !isInCurrentArea : isInCurrentArea) continue;
        if (!CClock::GetIsTimeInRange(entrance->m_nTimeOn, entrance->m_nTimeOff)) continue;

        const CRect& rect = entrance->m_recEntrance;
        const CVector middle((rect.left + rect.right) / 2, (rect.top + rect.bottom) / 2, entrance->m_fEntranceZ);
        if (!IsInRange(middle, centre)) continue;

        const CVector half(std::abs(rect.right - rect.left) / 2, std::abs(rect.top - rect.bottom) / 2, ENTRANCE_Z_RANGE);
        const float cosine = std::cos(entrance->m_fEntranceAngle), sine = std::sin(entrance->m_fEntranceAngle);
        CVector corners[8];
        for (int k = 0; k < 8; ++k) {
            const CVector local = BoxCorner(half * -1.0f, half, k);
            // The game turns the player by +angle into the rectangle, so the rectangle is turned by -angle.
            corners[k] = middle + CVector(cosine * local.x + sine * local.y, cosine * local.y - sine * local.x, local.z);
        }
        m_renderer.AddBox(corners, m_settings.entrances);
    }
}

// The spray only has to reach the centre of a tag.
void PlaceHitboxes::AddGraffiti(const CVector& centre) {
    // plugin-sdk declares CTagManager's variables but does not define them. 1.0 US addresses:
    const auto* tags = reinterpret_cast<const tTagDesc*>(0xA9A8C0);
    const int count = std::min<int>(*reinterpret_cast<const int*>(0xA9AD70), CTagManager::MAX_TAGS);
    for (int i = 0; i < count; ++i) {
        CEntity* tag = tags[i].m_pEntity;
        if (tag && IsInRange(tag->GetPosition(), centre))
            m_renderer.AddSphere(tag->GetPosition(), SPRAY_RADIUS, m_settings.graffiti);
    }
}

void PlaceHitboxes::AddScriptAreas(const CVector& centre) {
    for (const ScriptArea& area : m_scriptAreas.GetAreas()) {
        CVector min = area.min, max = area.max;
        if (!area.hasHeight) {
            min.z = centre.z - 1.0f;
            max.z = centre.z + 3.0f;
        }
        const CVector nearest(std::clamp(centre.x, min.x, max.x), std::clamp(centre.y, min.y, max.y),
                              std::clamp(centre.z, min.z, max.z));
        if (!IsInRange(nearest, centre)) continue;

        const HitboxType& type = IsRaceCheckpoint(area) ? m_settings.raceCheckpoints : m_settings.missionAreas;
        if (type.alpha <= 0) continue;
        CVector corners[8];
        for (int i = 0; i < 8; ++i)
            corners[i] = BoxCorner(min, max, i);
        m_renderer.AddBox(corners, type);
    }
}

bool PlaceHitboxes::IsInRange(const CVector& position, const CVector& centre) const {
    return IsNear(position, centre, static_cast<float>(m_settings.distance));
}
