#include "WireframeRenderer.h"

#include "ScopedRenderState.h"

#include <CCamera.h>

#include <cmath>

namespace {

constexpr int   CIRCLE_SEGMENTS = 12;
constexpr int   BATCH_VERTICES  = 2000; // must be even: two vertices per line
constexpr float DEPTH_PULL     = 0.005f; // part of the way to the camera

} // namespace

void WireframeRenderer::AddLine(const CVector& a, const CVector& b, const HitboxType& type) {
    const CRGBA& colour = type.colour;
    const auto alpha = static_cast<unsigned char>(type.alpha * 255 / 100);
    // Collision often lies exactly on the visible surface, where the lines would flicker. Moving them
    // straight towards the camera keeps them at the same place on the screen.
    const CVector camera = TheCamera.GetPosition();
    const float pull = type.depthTest ? DEPTH_PULL : 0.0f;
    for (const CVector& corner : { a, b }) {
        const CVector point = corner + (camera - corner) * pull;
        RwIm3DVertex vertex{};
        RwIm3DVertexSetPos(&vertex, point.x, point.y, point.z);
        RwIm3DVertexSetRGBA(&vertex, colour.r, colour.g, colour.b, alpha);
        (type.depthTest ? m_depthTestedLines : m_xrayLines).push_back(vertex);
    }
}

// Evenly spaced rings along each world axis. A single ring sits at the centre.
void WireframeRenderer::AddSphere(const CVector& centre, float radius, const HitboxType& type) {
    constexpr float STEP = 6.2831853f / CIRCLE_SEGMENTS;
    const int rings = m_settings.sphereDensity;
    for (int ring = 1; ring <= rings; ++ring) {
        const float height = radius * (2.0f * ring / (rings + 1) - 1.0f);
        const float ringRadius = std::sqrt(radius * radius - height * height);
        for (int axis = 0; axis < 3; ++axis) {
            const auto pointAt = [&](int segment) {
                const float u = std::cos(segment * STEP) * ringRadius;
                const float v = std::sin(segment * STEP) * ringRadius;
                const CVector offset = axis == 0 ? CVector(height, u, v)
                                     : axis == 1 ? CVector(u, height, v)
                                                 : CVector(u, v, height);
                return centre + offset;
            };
            for (int i = 0; i < CIRCLE_SEGMENTS; ++i)
                AddLine(pointAt(i), pointAt(i + 1), type);
        }
    }
}

void WireframeRenderer::AddBox(const CVector (&corners)[8], const HitboxType& type) {
    // Corners joined by an edge differ in exactly one bit.
    for (int i = 0; i < 8; ++i)
        for (int bit = 1; bit < 8; bit <<= 1)
            if (!(i & bit))
                AddLine(corners[i], corners[i | bit], type);

    // Evenly spaced rings around the box, across each axis.
    const int rings = m_settings.boxDensity;
    for (int axis = 0; axis < 3; ++axis) {
        const int along = 1 << axis, u = 1 << (axis + 1) % 3, v = 1 << (axis + 2) % 3;
        const int loop[] = { 0, u, u | v, v };
        for (int ring = 1; ring <= rings; ++ring) {
            const CVector offset = (corners[along] - corners[0]) * (static_cast<float>(ring) / (rings + 1));
            for (int i = 0; i < 4; ++i)
                AddLine(corners[loop[i]] + offset, corners[loop[(i + 1) % 4]] + offset, type);
        }
    }
}

void WireframeRenderer::Flush() {
    Flush(m_depthTestedLines, true);
    Flush(m_xrayLines, false);
}

void WireframeRenderer::Flush(Lines& lines, bool isDepthTested) {
    if (lines.empty()) return;

    ScopedRenderState texture(rwRENDERSTATETEXTURERASTER, nullptr);
    ScopedRenderState depthTest(rwRENDERSTATEZTESTENABLE, reinterpret_cast<void*>(isDepthTested ? TRUE : FALSE));
    ScopedRenderState depthWrite(rwRENDERSTATEZWRITEENABLE, reinterpret_cast<void*>(FALSE));
    ScopedRenderState blending(rwRENDERSTATEVERTEXALPHAENABLE, reinterpret_cast<void*>(TRUE));
    ScopedRenderState sourceBlend(rwRENDERSTATESRCBLEND, reinterpret_cast<void*>(rwBLENDSRCALPHA));
    ScopedRenderState destBlend(rwRENDERSTATEDESTBLEND, reinterpret_cast<void*>(rwBLENDINVSRCALPHA));
    ScopedRenderState fog(rwRENDERSTATEFOGENABLE, reinterpret_cast<void*>(FALSE));

    const int total = static_cast<int>(lines.size());
    for (int start = 0; start < total; start += BATCH_VERTICES) {
        const int count = total - start < BATCH_VERTICES ? total - start : BATCH_VERTICES;
        if (RwIm3DTransform(&lines[start], count, nullptr, 0)) {
            RwIm3DRenderPrimitive(rwPRIMTYPELINELIST);
            RwIm3DEnd();
        }
    }
    lines.clear(); // keeps the memory for the next frame
}
