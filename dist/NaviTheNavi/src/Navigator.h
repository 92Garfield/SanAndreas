#pragma once

#include "Collectibles.h"
#include "MapDrawing.h"
#include "RouteFinder.h"

#include <vector>

struct tRadarTrace;

// Follows the player's map marker: snaps it to collectibles and keeps a route to it up to date.
class Navigator {
public:
    explicit Navigator(const StreetGraph& streets) : m_finder(streets) {}

    // Call while a map is being drawn. Takes the collectibles that are visible on it.
    void Update(const std::vector<Collectible>& shown);
    void Draw(MapDrawing& drawing) const;

private:
    enum class Travel { OnFoot, Driving, Direct }; // Direct: boats and aircraft do not follow streets

    static Travel GetTravel();
    void SnapToCollectible(tRadarTrace& marker, const std::vector<Collectible>& shown) const;
    bool NeedsNewRoute(Travel travel, bool isNewTarget);
    void FindRoute(Travel travel, float height);
    void FollowRoute();

    RouteFinder m_finder;
    bool m_hasTarget = false;
    Point m_target, m_player;
    unsigned m_markerId = 0; // of the last marker seen, 0 for none

    Travel m_travel = Travel::OnFoot;
    std::vector<Point> m_route; // along the streets, empty for a direct line
    size_t m_segment = 0;       // the part of the route the player is at: from this point to the next
    Point m_nearest;            // the point of the route nearest to the player
    float m_offRoute = 0;       // distance to that point

    Point m_searchedAt;         // where the player was at the last search
    unsigned m_searchedMs = 0;
};
