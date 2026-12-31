#include "Navigator.h"

#include <common.h>
#include <CGame.h>
#include <CMenuManager.h>
#include <CRadar.h>
#include <CVehicle.h>
#include <eModelID.h>

#include <algorithm>

namespace {

constexpr float    SNAP_DISTANCE     = 8.0f;   // on the 448-line screen layout
constexpr float    ARRIVED_DISTANCE  = 20.0f;  // metres, like all below
constexpr float    OFF_ROUTE         = 40.0f;
constexpr float    MIN_MOVE          = 25.0f;  // no new search before the player or the target has moved this far
constexpr float    MUCH_CLOSER       = 50.0f;  // another automatic target must be this much closer to take over
constexpr float    LOOK_AHEAD        = 300.0f; // how far along the route to look for the player
constexpr float    SHOW_GAP          = 8.0f;   // shortest off-street line worth drawing
constexpr unsigned MIN_SEARCH_GAP_MS = 1000;

const CRGBA ROUTE_COLOUR(190, 90, 255, 255), OFF_STREET_COLOUR(190, 90, 255, 130);
constexpr float ROUTE_WIDTH = 2.4f, OFF_STREET_WIDTH = 1.4f;

bool IsMarker(const tRadarTrace& trace) { return trace.m_bInUse && trace.m_nRadarSprite == RADAR_SPRITE_WAYPOINT; }

tRadarTrace* FindMarker() {
    if (const int handle = FrontEndMenuManager.m_nTargetBlipIndex) {
        const int index = CRadar::GetActualBlipArrayIndex(handle);
        if (index >= 0 && IsMarker(CRadar::ms_RadarTrace[index])) return &CRadar::ms_RadarTrace[index];
    }
    // After loading a save, the game may have the marker but no longer its handle.
    tRadarTrace* first = CRadar::ms_RadarTrace;
    tRadarTrace* last = first + MAX_RADAR_TRACES;
    tRadarTrace* found = std::find_if(first, last, IsMarker);
    return found == last ? nullptr : found;
}

Point ToPoint(const CVector& position) { return { position.x, position.y }; }

Point NearestOnLine(Point position, Point a, Point b) {
    const float dx = b.x - a.x, dy = b.y - a.y, square = dx * dx + dy * dy;
    if (square <= 0) return a;
    const float along = std::clamp(((position.x - a.x) * dx + (position.y - a.y) * dy) / square, 0.0f, 1.0f);
    return { a.x + dx * along, a.y + dy * along };
}

} // namespace

int Navigator::SetMarker(const CVector& position, bool isHeightKnown) {
    ClearMarker();
    // The same way as the game's map screen does it.
    const int handle = CRadar::SetCoordBlip(BLIP_COORD, position, 0, BLIP_DISPLAY_BLIP_ONLY, nullptr);
    CRadar::SetBlipSprite(handle, RADAR_SPRITE_WAYPOINT);
    FrontEndMenuManager.m_nTargetBlipIndex = handle;
    if (const tRadarTrace* marker = FindMarker()) {
        m_markerId = GetBlipId(*marker);
        m_isMarkerSnapped = isHeightKnown;
    }
    return handle;
}

void Navigator::ClearMarker() {
    if (const tRadarTrace* marker = FindMarker())
        CRadar::ClearBlip(marker->m_nCounter << 16 | static_cast<int>(marker - CRadar::ms_RadarTrace));
    FrontEndMenuManager.m_nTargetBlipIndex = 0;
}

Navigator::Travel Navigator::GetTravel() {
    const CVehicle* vehicle = FindPlayerVehicle(-1, false);
    if (!vehicle) return Travel::OnFoot;
    if (vehicle->m_nModelIndex == MODEL_VORTEX) return Travel::Driving; // the hovercraft counts as a plane
    switch (vehicle->m_nVehicleSubClass) {
    case VEHICLE_HELI: case VEHICLE_PLANE: case VEHICLE_BOAT: case VEHICLE_TRAIN: case VEHICLE_FHELI: case VEHICLE_FPLANE:
        return Travel::Direct;
    case VEHICLE_BMX:
        return Travel::OnFoot;
    default:
        return Travel::Driving;
    }
}

void Navigator::Update(const std::vector<Collectible>& shown, const std::vector<RouteTarget>& autoTargets) {
    // Inside buildings, this is the position of the entrance.
    const CVector position = FindPlayerCentreOfWorld_NoInteriorShift(0);
    m_player = ToPoint(position);

    RouteTarget markerTarget{};
    const RouteTarget* target = nullptr;
    if (tRadarTrace* marker = FindMarker()) {
        const unsigned id = GetBlipId(*marker);
        if (id != m_markerId) m_isMarkerSnapped = MapDrawing::IsMapScreen() && SnapToCollectible(*marker, shown);
        m_markerId = id;
        markerTarget = { id, marker->m_vecPos };
        target = &markerTarget;
    } else {
        m_markerId = 0;
        target = ChooseTarget(autoTargets);
    }
    if (!target) {
        m_hasTarget = false;
        m_route.clear();
        m_corners.clear();
        return;
    }
    const bool isNewTarget = !IsCurrent(*target);
    m_hasTarget = true;
    m_targetId = target->id;
    m_target = ToPoint(target->position);
    m_targetHeight = target->position.z;
    m_isHeightKnown = target != &markerTarget || m_isMarkerSnapped;

    FollowRoute();
    const Travel travel = GetTravel();
    if (NeedsNewRoute(travel, isNewTarget)) FindRoute(travel, position.z);
}

bool Navigator::SnapToCollectible(tRadarTrace& marker, const std::vector<Collectible>& shown) const {
    const Point centre = MapDrawing::ToScreen({ marker.m_vecPos.x, marker.m_vecPos.y });
    float best = SNAP_DISTANCE * ScreenUnit();
    bool isFound = false;
    CVector position = marker.m_vecPos;
    for (const Collectible& item : shown) {
        const float distance = Distance(centre, MapDrawing::ToScreen({ item.position.x, item.position.y }));
        if (distance >= best) continue;
        best = distance;
        position = item.position;
        isFound = true;
    }
    marker.m_vecPos = position;
    return isFound;
}

// Blips can move and keep their id. Collectibles have no id but stay in place.
bool Navigator::IsCurrent(const RouteTarget& target) const {
    return m_hasTarget && target.id == m_targetId && (target.id || Distance(ToPoint(target.position), m_target) < 0.5f);
}

// The closest one, but keeps the current one if that is only a little further away.
const RouteTarget* Navigator::ChooseTarget(const std::vector<RouteTarget>& targets) const {
    const RouteTarget* best = nullptr;
    float bestDistance = 0;
    for (const RouteTarget& target : targets) {
        const float distance = Distance(m_player, ToPoint(target.position)) - (IsCurrent(target) ? MUCH_CLOSER : 0.0f);
        if (best && distance >= bestDistance) continue;
        best = &target;
        bestDistance = distance;
    }
    return best;
}

bool Navigator::NeedsNewRoute(Travel travel, bool isNewTarget) const {
    if (isNewTarget || travel != m_travel || !m_searchedMs) return true;
    if (travel == Travel::Direct || GetTickCount() - m_searchedMs < MIN_SEARCH_GAP_MS) return false;
    if (Distance(m_target, m_searchedTarget) > MIN_MOVE) return true;
    return CGame::currArea == 0 && (m_route.empty() || m_offRoute > OFF_ROUTE) && Distance(m_player, m_searchedAt) > MIN_MOVE;
}

void Navigator::FindRoute(Travel travel, float height) {
    m_travel = travel;
    m_searchedAt = m_player;
    m_searchedTarget = m_target;
    m_searchedMs = std::max<unsigned>(GetTickCount(), 1);
    m_route.clear();
    if (travel != Travel::Direct) m_route = m_finder.Find(m_player, &height, m_target, travel == Travel::Driving);
    m_corners = FindCorners(m_route);
    ++m_routeNumber;
    m_segment = 0;
    m_passed = 0;
    FollowRoute();
}

// Looks only ahead, so that the route does not jump back where it passes the same place twice.
void Navigator::FollowRoute() {
    if (m_route.size() < 2) return;
    const size_t segment = m_segment;
    m_nearest = NearestOnLine(m_player, m_route[segment], m_route[segment + 1]);
    m_offRoute = Distance(m_player, m_nearest);
    float ahead = 0;
    for (size_t i = segment + 1; i + 1 < m_route.size() && ahead < LOOK_AHEAD; ++i) {
        ahead += Distance(m_route[i - 1], m_route[i]);
        const Point point = NearestOnLine(m_player, m_route[i], m_route[i + 1]);
        const float distance = Distance(m_player, point);
        if (distance >= m_offRoute) continue;
        for (; m_segment < i; ++m_segment) m_passed += Distance(m_route[m_segment], m_route[m_segment + 1]);
        m_nearest = point;
        m_offRoute = distance;
    }
}

float Navigator::GetProgress() const {
    if (m_route.size() < 2) return 0;
    return m_passed + Distance(m_route[m_segment], m_nearest) - (m_offRoute > SHOW_GAP ? m_offRoute : 0.0f);
}

PathSpot Navigator::LookAhead(float distance) const {
    if (m_route.size() < 2) return WalkAlong({ m_player, m_target }, distance);
    std::vector<Point> way;
    if (m_offRoute > SHOW_GAP) way.push_back(m_player); // first back to the street
    way.push_back(m_nearest);
    float length = 0;
    for (size_t i = m_segment + 1; i < m_route.size() && length < distance + m_offRoute; ++i) {
        length += Distance(way.back(), m_route[i]);
        way.push_back(m_route[i]);
    }
    if (length < distance + m_offRoute) way.push_back(m_target);
    return WalkAlong(way, distance);
}

void Navigator::Draw(MapDrawing& drawing) const {
    if (!m_hasTarget || Distance(m_player, m_target) < ARRIVED_DISTANCE) return;
    if (m_route.size() < 2) {
        drawing.AddRoute({ m_player, m_target }, OFF_STREET_COLOUR, OFF_STREET_WIDTH);
        return;
    }
    std::vector<Point> rest{ m_nearest };
    rest.insert(rest.end(), m_route.begin() + m_segment + 1, m_route.end());
    if (Distance(m_player, rest.front()) > SHOW_GAP)
        drawing.AddRoute({ m_player, rest.front() }, OFF_STREET_COLOUR, OFF_STREET_WIDTH);
    if (Distance(rest.back(), m_target) > SHOW_GAP)
        drawing.AddRoute({ rest.back(), m_target }, OFF_STREET_COLOUR, OFF_STREET_WIDTH);
    drawing.AddRoute(rest, ROUTE_COLOUR, ROUTE_WIDTH);
}
