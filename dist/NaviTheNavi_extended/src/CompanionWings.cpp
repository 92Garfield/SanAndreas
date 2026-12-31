#include "CompanionWings.h"

#include "ScopedRenderState.h"

#include <plugin.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

unsigned char ToByte(float value) { return static_cast<unsigned char>(std::clamp(value, 0.0f, 255.0f)); }

// Collects triangles in the firefly's own space: x to the right, y forward, z up.
class Mesh {
public:
    explicit Mesh(const Pose& pose) : m_pose(pose) {}

    CVector Turn(const CVector& v) const { return m_pose.right * v.x + m_pose.forward * v.y + m_pose.up * v.z; }

    void Add(const CVector& point, const CVector& colour, float alpha) {
        const CVector place = m_pose.position + Turn(point) * m_pose.size;
        RwIm3DVertex vertex{};
        RwIm3DVertexSetPos(&vertex, place.x, place.y, place.z);
        RwIm3DVertexSetRGBA(&vertex, ToByte(colour.x), ToByte(colour.y), ToByte(colour.z), ToByte(alpha));
        m_vertices.push_back(vertex);
    }

    void Draw() {
        if (m_vertices.empty()) return;
        if (RwIm3DTransform(m_vertices.data(), static_cast<unsigned>(m_vertices.size()), nullptr, 0)) {
            RwIm3DRenderPrimitive(rwPRIMTYPETRILIST);
            RwIm3DEnd();
        }
        m_vertices.clear();
    }

private:
    const Pose& m_pose;
    std::vector<RwIm3DVertex> m_vertices;
};

// A large swept-back wing and a small one behind it on each side, clear at the root and lit at the edge.
void AddWings(Mesh& mesh, const CVector& neon, float flap) {
    struct Shape { float root, chord, span, sweep, angle; };
    const Shape shapes[] = { { 0.085f, 0.100f, 0.300f, 0.170f, 0.25f + flap * 0.70f },
                             { -0.020f, 0.070f, 0.190f, 0.150f, 0.05f - flap * 0.55f } };
    for (const Shape& shape : shapes)
        for (const float side : { -1.0f, 1.0f }) {
            const auto at = [&](float out, float y) {
                return CVector(side * (0.020f + std::cos(shape.angle) * out), y, std::sin(shape.angle) * out);
            };
            const CVector front = at(0, shape.root), back = at(0, shape.root - shape.chord);
            const CVector shoulder = at(shape.span * 0.55f, shape.root - shape.sweep * 0.25f);
            const CVector tip = at(shape.span, shape.root - shape.sweep);
            const CVector rear = at(shape.span * 0.50f, shape.root - shape.sweep * 0.55f - shape.chord * 0.6f);
            const CVector pale = neon * 0.35f + CVector(160, 165, 170);
            const auto add = [&](const CVector& a, float alphaA, const CVector& b, float alphaB, const CVector& c, float alphaC) {
                mesh.Add(a, alphaA > 150 ? neon : pale, alphaA);
                mesh.Add(b, alphaB > 150 ? neon : pale, alphaB);
                mesh.Add(c, alphaC > 150 ? neon : pale, alphaC);
            };
            add(front, 110, shoulder, 170, rear, 90);
            add(front, 110, rear, 90, back, 80);
            add(shoulder, 170, tip, 220, rear, 90);
        }
}

} // namespace

void DrawWings(const Pose& pose) {
    ScopedRenderState texture(rwRENDERSTATETEXTURERASTER, nullptr);
    ScopedRenderState depthTest(rwRENDERSTATEZTESTENABLE, reinterpret_cast<void*>(TRUE));
    ScopedRenderState depthWrite(rwRENDERSTATEZWRITEENABLE, reinterpret_cast<void*>(FALSE)); // see-through parts must not hide each other
    ScopedRenderState blending(rwRENDERSTATEVERTEXALPHAENABLE, reinterpret_cast<void*>(TRUE));
    ScopedRenderState sourceBlend(rwRENDERSTATESRCBLEND, reinterpret_cast<void*>(rwBLENDSRCALPHA));
    ScopedRenderState destBlend(rwRENDERSTATEDESTBLEND, reinterpret_cast<void*>(rwBLENDINVSRCALPHA));
    ScopedRenderState culling(rwRENDERSTATECULLMODE, reinterpret_cast<void*>(rwCULLMODECULLNONE));
    ScopedRenderState fog(rwRENDERSTATEFOGENABLE, reinterpret_cast<void*>(FALSE));
    ScopedRenderState alphaLimit(rwRENDERSTATEALPHATESTFUNCTIONREF, nullptr);
    Mesh mesh(pose);
    AddWings(mesh, pose.colour, pose.flap);
    mesh.Draw();
}
