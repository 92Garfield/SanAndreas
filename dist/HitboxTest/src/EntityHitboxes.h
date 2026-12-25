#pragma once

#include "Settings.h"
#include "WireframeRenderer.h"

#include <CPed.h>
#include <CVehicle.h>

// Hitboxes of things that move or can be hit: peds, vehicles and objects, with their weak spots.
class EntityHitboxes {
public:
    EntityHitboxes(const Settings& settings, WireframeRenderer& renderer) : m_settings(settings), m_renderer(renderer) {}

    void Add(const CVector& centre);

private:
    void AddPed(CPed* ped);
    void AddFuelTank(CVehicle* vehicle);
    void AddCollisionModel(CEntity* entity, const HitboxType& type);

    const Settings& m_settings;
    WireframeRenderer& m_renderer;
};
