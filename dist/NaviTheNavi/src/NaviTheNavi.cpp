#include "NaviTheNavi.h"

#include "AutoTargets.h"
#include "MapDrawing.h"

#include <common.h>

NaviTheNavi::NaviTheNavi() {
    using plugin::Events;
    if (!plugin::ValidateGameVersion()) return;
    Events::initGameEvent += [this] { LoadStreets(); };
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

void NaviTheNavi::DrawOnMap() {
    if (!FindPlayerPed()) return;
    const std::vector<Collectible> shown = ListRemaining(m_settings);
    m_navigator.Update(shown, ListAutoTargets(m_settings, shown));
    MapDrawing drawing;
    m_navigator.Draw(drawing);
    for (const Collectible& item : shown)
        drawing.AddMarker(item.type, { item.position.x, item.position.y });
}
