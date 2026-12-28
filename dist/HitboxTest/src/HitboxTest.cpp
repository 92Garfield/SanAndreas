#include "HitboxTest.h"

#include <common.h>

namespace {

constexpr int TOGGLE_KEY = VK_F9;

} // namespace

HitboxTest::HitboxTest() : m_toggleKey(TOGGLE_KEY) {
    using plugin::Events;
    if (!plugin::ValidateGameVersion()) return;
    Events::initGameEvent += [this] { m_scriptAreas.InstallHooks(); };
    Events::reInitGameEvent += [this] { m_scriptAreas.Clear(); };
    Events::gameProcessEvent += [this] { Update(); };
    Events::renderEffectsEvent += [this] { if (m_enabled) Draw(); };
    Events::drawHudEvent += [this] { m_menu.Draw(); };
}

void HitboxTest::Update() {
    m_scriptAreas.ForgetOld();
    if (m_toggleKey.IsNew()) m_enabled = !m_enabled;
    m_menu.Update();
}

void HitboxTest::Draw() {
    CPed* player = FindPlayerPed();
    if (!player) return;
    const CVector centre = player->GetPosition();
    m_entities.Add(centre);
    m_places.Add(centre);
    m_world.Add(centre);
    m_renderer.Flush();
}
