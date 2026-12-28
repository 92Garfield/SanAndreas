#include "EntityHitboxes.h"

#include "CollisionShapes.h"
#include "Geometry.h"

#include <CModelInfo.h>
#include <CPedModelInfo.h>
#include <CPools.h>
#include <CVehicleModelInfo.h>

namespace {

// Values the game itself uses for these checks.
constexpr int   HEAD_BODY_PART  = 9;
constexpr int   FUEL_CAP_DUMMY  = 8;
constexpr float FUEL_CAP_RADIUS = 0.25f;

template <typename Pool, typename Action>
void ForEachNearby(Pool* pool, const CVector& centre, int distance, Action action) {
    if (!pool) return;
    for (int i = 0; i < pool->m_nSize; ++i) {
        auto* entity = pool->GetAt(i);
        if (!entity || !entity->m_pRwObject || !entity->bIsVisible) continue;
        if (!IsNear(entity->GetPosition(), centre, static_cast<float>(distance))) continue;
        if (entity->GetIsOnScreen()) action(entity);
    }
}

} // namespace

void EntityHitboxes::Add(const CVector& centre) {
    const int distance = m_settings.distance;
    if (m_settings.peds.IsShown() || m_settings.heads.IsShown())
        ForEachNearby(CPools::ms_pPedPool, centre, distance, [this](CPed* ped) { AddPed(ped); });
    if (m_settings.vehicles.IsShown())
        ForEachNearby(CPools::ms_pVehiclePool, centre, distance,
                      [this](CVehicle* vehicle) { AddCollisionModel(vehicle, m_settings.vehicles); });
    if (m_settings.objects.IsShown())
        ForEachNearby(CPools::ms_pObjectPool, centre, distance,
                      [this](CObject* object) { AddCollisionModel(object, m_settings.objects); });
    if (m_settings.fuelTanks.IsShown())
        ForEachNearby(CPools::ms_pVehiclePool, centre, distance, [this](CVehicle* vehicle) { AddFuelTank(vehicle); });
}

// The engine moves the bullet hit spheres to the ped's current pose, in world space.
void EntityHitboxes::AddPed(CPed* ped) {
    CBaseModelInfo* info = CModelInfo::GetModelInfo(ped->m_nModelIndex);
    if (!info || info->GetModelType() != MODEL_INFO_PED) return;

    // CPedModelInfo::AnimatePedColModelSkinnedWorld(RpClump*), 1.0 US
    CColModel* model = plugin::CallMethodAndReturn<CColModel*, 0x4C7170>(info, ped->m_pRwClump);
    CCollisionData* data = model ? model->m_pColData : nullptr;
    if (!data || !data->m_pSpheres) return;

    for (int i = 0; i < data->m_nNumSpheres; ++i) {
        const CColSphere& sphere = data->m_pSpheres[i];
        const HitboxType& type = sphere.m_nFlags == HEAD_BODY_PART ? m_settings.heads : m_settings.peds;
        if (type.IsShown()) m_renderer.AddSphere(sphere.m_vecCenter, sphere.m_fRadius, type);
    }
}

// A player's shot that lands this close to the fuel cap destroys the vehicle.
void EntityHitboxes::AddFuelTank(CVehicle* vehicle) {
    if (!vehicle->bPetrolTankIsWeakPoint) return;
    CBaseModelInfo* info = CModelInfo::GetModelInfo(vehicle->m_nModelIndex);
    if (!info || info->GetModelType() != MODEL_INFO_VEHICLE) return;
    const auto* vehicleStruct = static_cast<CVehicleModelInfo*>(info)->m_pVehicleStruct;
    if (!vehicleStruct) return;
    const CVector& cap = vehicleStruct->m_avDummyPos[FUEL_CAP_DUMMY];
    if (cap.x == 0.0f && cap.y == 0.0f && cap.z == 0.0f) return; // this model has no fuel cap
    m_renderer.AddSphere(vehicle->TransformFromObjectSpace(cap), FUEL_CAP_RADIUS, m_settings.fuelTanks);
}

// Vehicles and objects: the collision model is stored relative to the entity.
void EntityHitboxes::AddCollisionModel(CEntity* entity, const HitboxType& type) {
    CColModel* model = entity->GetColModel();
    CCollisionData* data = model ? model->m_pColData : nullptr;
    if (!data) return;

    AddSpheresAndBoxes(m_renderer, entity, *data, type);

    if (data->m_pTriangles && data->m_pVertices)
        for (int i = 0; i < data->m_nNumTriangles; ++i) {
            const CColTriangle& triangle = data->m_pTriangles[i];
            const int indices[3] = { triangle.m_nVertA, triangle.m_nVertB, triangle.m_nVertC };
            CVector points[3];
            for (int k = 0; k < 3; ++k) {
                CVector local;
                data->GetTrianglePoint(local, indices[k]);
                points[k] = entity->TransformFromObjectSpace(local);
            }
            for (int k = 0; k < 3; ++k)
                m_renderer.AddLine(points[k], points[(k + 1) % 3], type);
            m_renderer.AddTriangle(points[0], points[1], points[2], type);
        }
}
