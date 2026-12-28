#pragma once

#include "EntityHitboxes.h"
#include "KeyPress.h"
#include "PlaceHitboxes.h"
#include "ScriptAreaTracker.h"
#include "Settings.h"
#include "SettingsMenu.h"
#include "WireframeRenderer.h"
#include "WorldHitboxes.h"

// The mod itself: owns all parts and connects them to the game's events.
class HitboxTest {
public:
    HitboxTest();
    HitboxTest(const HitboxTest&) = delete;
    HitboxTest& operator=(const HitboxTest&) = delete;

private:
    void Update();
    void Draw();

    // The parts below keep references to the ones above them, so the order matters.
    Settings m_settings;
    WireframeRenderer m_renderer{ m_settings };
    ScriptAreaTracker m_scriptAreas;
    EntityHitboxes m_entities{ m_settings, m_renderer };
    PlaceHitboxes m_places{ m_settings, m_scriptAreas, m_renderer };
    WorldHitboxes m_world{ m_settings, m_renderer };
    SettingsMenu m_menu{ m_settings };

    KeyPress m_toggleKey;
    bool m_enabled = true;
};
