#pragma once

#include "AutoTargets.h"
#include "Collectibles.h"
#include "Flight.h"
#include "MapDrawing.h"
#include "RouteFinder.h"

#include <vector>

struct tRadarTrace;

// Leads to the player's map marker, which it snaps to collectibles, or without one to the closest automatic target.
// Keeps the route up to date.
class Navigator {
public:
    explicit Navigator(const StreetGraph& streets) : m_finder(streets) {}

    // Call once per frame, on the map screen too. Takes the collectibles that are visible on the map.
    void Update(const std::vector<Collectible>& shown, const std::vector<RouteTarget>& autoTargets);
    void Draw(MapDrawing& drawing) const;

    // Replaces the player's map marker. Returns the handle of the new one.
    int SetMarker(const CVector& position, bool isHeightKnown);
    void ClearMarker();
    bool HasMarker() const { return m_hasTarget && m_markerId; }

    bool HasTarget() const { return m_hasTarget; }
    CVector GetTarget() const { return { m_target.x, m_target.y, m_targetHeight }; }
    bool IsTargetHeightKnown() const { return m_isHeightKnown; } // not for a marker set by hand
    Point GetPlayer() const { return m_player; }
    bool IsDirect() const { return m_travel == Travel::Direct; }
    // The place this far ahead on the way to the target.
    PathSpot LookAhead(float distance) const;
    // How far along the route the player is. Less by the way back to the street if the player has left it.
    float GetProgress() const;
    // Sharp corners, as distances along the route.
    const std::vector<float>& GetCorners() const { return m_corners; }
    // Changes with every new route.
    unsigned GetRouteNumber() const { return m_routeNumber; }

private:
    enum class Travel { OnFoot, Driving, Direct }; // Direct: boats and aircraft do not follow streets

    static Travel GetTravel();
    // Returns whether there was one close enough.
    bool SnapToCollectible(tRadarTrace& marker, const std::vector<Collectible>& shown) const;
    bool IsCurrent(const RouteTarget& target) const;
    const RouteTarget* ChooseTarget(const std::vector<RouteTarget>& targets) const;
    bool NeedsNewRoute(Travel travel, bool isNewTarget) const;
    void FindRoute(Travel travel, float height);
    void FollowRoute();

    RouteFinder m_finder;
    bool m_hasTarget = false;
    Point m_target, m_player;
    float m_targetHeight = 0;
    bool m_isHeightKnown = false;
    bool m_isMarkerSnapped = false;
    unsigned m_targetId = 0; // as in RouteTarget
    unsigned m_markerId = 0; // of the last marker seen, 0 for none

    Travel m_travel = Travel::OnFoot;
    std::vector<Point> m_route; // along the streets, empty for a direct line
    std::vector<float> m_corners;
    unsigned m_routeNumber = 0;
    float m_passed = 0;         // length of the route up to the current segment
    size_t m_segment = 0;       // the part of the route the player is at: from this point to the next
    Point m_nearest;            // the point of the route nearest to the player
    float m_offRoute = 0;       // distance to that point

    Point m_searchedAt;         // where the player was at the last search
    Point m_searchedTarget;     // where the target was then
    unsigned m_searchedMs = 0;
};
