#include "WireframeRenderer.h"

#include "ScopedRenderState.h"

#include <CCamera.h>

#include <cmath>

namespace {

constexpr int   CIRCLE_SEGMENTS = 12;
constexpr int   SPHERE_BANDS    = 6;    // of filled spheres, from pole to pole
constexpr int   BATCH_VERTICES  = 1998; // must fit whole lines and whole triangles: a multiple of 6
constexpr float DEPTH_PULL     = 0.005f; // part of the way to the camera

} // namespace

RwIm3DVertex WireframeRenderer::MakeVertex(const CVector& position, const HitboxType& type, int alpha) {
    // Collision often lies exactly on the visible surface, where the shapes would flicker. Moving them
    // straight towards the camera keeps them at the same place on the screen.
    const float pull = type.depthTest ? DEPTH_PULL : 0.0f;
    const CVector point = position + (TheCamera.GetPosition() - position) * pull;
    RwIm3DVertex vertex{};
    RwIm3DVertexSetPos(&vertex, point.x, point.y, point.z);
    RwIm3DVertexSetRGBA(&vertex, type.colour.r, type.colour.g, type.colour.b, static_cast<unsigned char>(alpha * 255 / 100));
    return vertex;
}

void WireframeRenderer::AddLine(const CVector& a, const CVector& b, const HitboxType& type) {
    if (type.alpha <= 0) return;
    for (const CVector* point : { &a, &b })
        ShapesFor(type).lines.push_back(MakeVertex(*point, type, type.alpha));
}

void WireframeRenderer::AddTriangle(const CVector& a, const CVector& b, const CVector& c, const HitboxType& type) {
    if (type.fillAlpha <= 0) return;
    for (const CVector* point : { &a, &b, &c })
        ShapesFor(type).triangles.push_back(MakeVertex(*point, type, type.fillAlpha));
}

// Evenly spaced rings along each world axis. A single ring sits at the centre.
void WireframeRenderer::AddSphere(const CVector& centre, float radius, const HitboxType& type) {
    if (type.fillAlpha > 0) FillSphere(centre, radius, type);
    if (type.alpha <= 0) return;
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

// Bands from the bottom to the top, each made of flat pieces.
void WireframeRenderer::FillSphere(const CVector& centre, float radius, const HitboxType& type) {
    constexpr float HALF_TURN = 3.1415927f;
    const auto pointAt = [&](int band, int segment) {
        const float height = -std::cos(band * HALF_TURN / SPHERE_BANDS) * radius;
        const float bandRadius = std::sin(band * HALF_TURN / SPHERE_BANDS) * radius;
        const float angle = segment * 2.0f * HALF_TURN / CIRCLE_SEGMENTS;
        return centre + CVector(std::cos(angle) * bandRadius, std::sin(angle) * bandRadius, height);
    };
    for (int band = 0; band < SPHERE_BANDS; ++band)
        for (int i = 0; i < CIRCLE_SEGMENTS; ++i) {
            const CVector low = pointAt(band, i), nextLow = pointAt(band, i + 1);
            const CVector high = pointAt(band + 1, i), nextHigh = pointAt(band + 1, i + 1);
            // The first and last band end in a point, so one of their triangles is empty.
            if (band > 0) AddTriangle(low, nextLow, nextHigh, type);
            if (band < SPHERE_BANDS - 1) AddTriangle(low, nextHigh, high, type);
        }
}

void WireframeRenderer::AddBox(const CVector (&corners)[8], const HitboxType& type) {
    // Corners joined by an edge differ in exactly one bit.
    for (int i = 0; i < 8; ++i)
        for (int bit = 1; bit < 8; bit <<= 1)
            if (!(i & bit))
                AddLine(corners[i], corners[i | bit], type);

    // Across each axis: the two filled sides, and evenly spaced rings around the box.
    const int rings = m_settings.boxDensity;
    for (int axis = 0; axis < 3; ++axis) {
        const int along = 1 << axis, u = 1 << (axis + 1) % 3, v = 1 << (axis + 2) % 3;
        const int loop[] = { 0, u, u | v, v };
        for (const int side : { 0, along }) {
            AddTriangle(corners[side], corners[side | u], corners[side | u | v], type);
            AddTriangle(corners[side], corners[side | u | v], corners[side | v], type);
        }
        for (int ring = 1; ring <= rings; ++ring) {
            const CVector offset = (corners[along] - corners[0]) * (static_cast<float>(ring) / (rings + 1));
            for (int i = 0; i < 4; ++i)
                AddLine(corners[loop[i]] + offset, corners[loop[(i + 1) % 4]] + offset, type);
        }
    }
}

void WireframeRenderer::Flush() {
    Flush(m_depthTested, true);
    Flush(m_xray, false);
}

void WireframeRenderer::Flush(Shapes& shapes, bool isDepthTested) {
    if (shapes.lines.empty() && shapes.triangles.empty()) return;

    ScopedRenderState texture(rwRENDERSTATETEXTURERASTER, nullptr);
    ScopedRenderState depthTest(rwRENDERSTATEZTESTENABLE, reinterpret_cast<void*>(isDepthTested ? TRUE : FALSE));
    ScopedRenderState depthWrite(rwRENDERSTATEZWRITEENABLE, reinterpret_cast<void*>(FALSE));
    ScopedRenderState blending(rwRENDERSTATEVERTEXALPHAENABLE, reinterpret_cast<void*>(TRUE));
    ScopedRenderState sourceBlend(rwRENDERSTATESRCBLEND, reinterpret_cast<void*>(rwBLENDSRCALPHA));
    ScopedRenderState destBlend(rwRENDERSTATEDESTBLEND, reinterpret_cast<void*>(rwBLENDINVSRCALPHA));
    ScopedRenderState fog(rwRENDERSTATEFOGENABLE, reinterpret_cast<void*>(FALSE));
    ScopedRenderState culling(rwRENDERSTATECULLMODE, reinterpret_cast<void*>(rwCULLMODECULLNONE));
    // The game drops pixels below a certain alpha, which would hide a faint fill.
    ScopedRenderState alphaLimit(rwRENDERSTATEALPHATESTFUNCTIONREF, nullptr);

    Flush(shapes.triangles, rwPRIMTYPETRILIST);
    Flush(shapes.lines, rwPRIMTYPELINELIST); // on top of the fill
}

void WireframeRenderer::Flush(Vertices& vertices, RwPrimitiveType primitive) {
    const int total = static_cast<int>(vertices.size());
    for (int start = 0; start < total; start += BATCH_VERTICES) {
        const int count = total - start < BATCH_VERTICES ? total - start : BATCH_VERTICES;
        if (RwIm3DTransform(&vertices[start], count, nullptr, 0)) {
            RwIm3DRenderPrimitive(primitive);
            RwIm3DEnd();
        }
    }
    vertices.clear(); // keeps the memory for the next frame
}
