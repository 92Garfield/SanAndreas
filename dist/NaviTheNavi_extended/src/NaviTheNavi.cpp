#include "NaviTheNavi.h"

#include "AutoTargets.h"
#include "MapDrawing.h"

#include <common.h>
#include <CCutsceneMgr.h>

NaviTheNavi::NaviTheNavi() {
    using plugin::Events;
    if (!plugin::ValidateGameVersion()) return;
    Events::initGameEvent += [this] { LoadStreets(); };
    Events::gameProcessEvent += [this] {
        m_tips.Update(m_settings.hasCompanion && !CCutsceneMgr::ms_running); // may set the marker for the route
        UpdateRoute();
        m_companion.Update(m_tips.IsTalking(), Tips::GetSpeakerPlace());
    };
    Events::renderEffectsEvent += [this] { m_companion.Draw(); };
    Events::drawHudEvent += [this] {
        Point speaker;
        if (m_companion.FindOnScreen(speaker)) m_tips.Draw(speaker, m_companion.GetColour());
    };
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
