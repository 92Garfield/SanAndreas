#include "NaviTheNavi.h"

#include "AutoTargets.h"
#include "MapDrawing.h"

#include <common.h>

NaviTheNavi::NaviTheNavi() {
    using plugin::Events;
    if (!plugin::ValidateGameVersion()) return;
    Events::initGameEvent += [this] { LoadStreets(); };
    Events::gameProcessEvent += [this] {
        UpdateRoute();
        m_companion.Update();
    };
    Events::renderEffectsEvent += [this] { m_companion.DrawTrail(); };
    // The game draws its map icons through one function, both on the minimap and on the map screen.
    // Drawing just before it puts our things above the map and below the game's icons.
    Events::drawBlipsEvent.before += [this] { DrawOnMap(); };
    Events::menuDrawingEvent += [this] { m_panel.UpdateAndDraw(); };
}

void NaviTheNavi::LoadStreets() {
    if (!m_streets.IsEmpty()) return;
    char path[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, path, MAX_PATH);
    std::string folder = path;
    folder.erase(folder.find_last_of('\\') + 1);
    m_streets.Load(folder + "data\\Paths\\"); // without streets, the route is a straight line
}

void NaviTheNavi::UpdateRoute() {
    if (!FindPlayerPed()) return;
    m_shown = ListRemaining(m_settings);
    m_navigator.Update(m_shown, ListAutoTargets(m_settings, m_shown));
}

void NaviTheNavi::DrawOnMap() {
    if (!FindPlayerPed()) return;
    if (MapDrawing::IsMapScreen()) UpdateRoute(); // the game itself stands still there
    MapDrawing drawing;
    m_navigator.Draw(drawing);
    for (const Collectible& item : m_shown)
        drawing.AddMarker(item.type, { item.position.x, item.position.y });
}
