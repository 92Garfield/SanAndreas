#pragma once

#include "Collectibles.h"
#include "Companion.h"
#include "MapPanel.h"
#include "Navigator.h"
#include "Settings.h"
#include "StreetGraph.h"
#include "Tips.h"

// The mod itself: owns all parts and connects them to the game's events.
class NaviTheNavi {
public:
    NaviTheNavi();
    NaviTheNavi(const NaviTheNavi&) = delete;
    NaviTheNavi& operator=(const NaviTheNavi&) = delete;

private:
    void LoadStreets();
    void UpdateRoute();
    void DrawOnMap();

    // The parts below keep references to the ones above them, so the order matters.
    Settings m_settings;
    StreetGraph m_streets;
    Navigator m_navigator{ m_streets };
    MapPanel m_panel{ m_settings };
    Companion m_companion{ m_settings, m_navigator };
    Tips m_tips{ m_navigator };
    std::vector<Collectible> m_shown; // on the map
};
