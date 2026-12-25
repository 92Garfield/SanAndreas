#pragma once

#include "ScriptAreaTracker.h"
#include "Settings.h"
#include "WireframeRenderer.h"

// Hitboxes of fixed places: building entrances, graffiti, mission areas and race checkpoints.
class PlaceHitboxes {
public:
    PlaceHitboxes(const Settings& settings, const ScriptAreaTracker& scriptAreas, WireframeRenderer& renderer)
        : m_settings(settings), m_scriptAreas(scriptAreas), m_renderer(renderer) {}

    void Add(const CVector& centre);

private:
    void AddEntrances(const CVector& centre);
    void AddGraffiti(const CVector& centre);
    void AddScriptAreas(const CVector& centre);
    bool IsInRange(const CVector& position, const CVector& centre) const;

    const Settings& m_settings;
    const ScriptAreaTracker& m_scriptAreas;
    WireframeRenderer& m_renderer;
};
