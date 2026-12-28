#pragma once

#include "Settings.h"
#include "WireframeRenderer.h"

#include <CCollisionData.h>
#include <CEntity.h>

// Draws the spheres and boxes of a collision model, which are stored relative to the entity.
void AddSpheresAndBoxes(WireframeRenderer& renderer, CEntity* entity, const CCollisionData& data, const HitboxType& type);
