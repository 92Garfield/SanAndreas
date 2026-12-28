#include "CollisionShapes.h"

#include "Geometry.h"

void AddSpheresAndBoxes(WireframeRenderer& renderer, CEntity* entity, const CCollisionData& data, const HitboxType& type) {
    if (data.m_pSpheres)
        for (int i = 0; i < data.m_nNumSpheres; ++i) {
            const CColSphere& sphere = data.m_pSpheres[i];
            renderer.AddSphere(entity->TransformFromObjectSpace(sphere.m_vecCenter), sphere.m_fRadius, type);
        }

    if (data.m_pBoxes)
        for (int i = 0; i < data.m_nNumBoxes; ++i) {
            const CBox& box = data.m_pBoxes[i];
            CVector corners[8];
            for (int k = 0; k < 8; ++k)
                corners[k] = entity->TransformFromObjectSpace(BoxCorner(box.m_vecMin, box.m_vecMax, k));
            renderer.AddBox(corners, type);
        }
}
