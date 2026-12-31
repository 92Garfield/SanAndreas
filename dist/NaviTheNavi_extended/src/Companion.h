#pragma once

#include "CompanionWings.h"
#include "Settings.h"
#include "StreetGraph.h"

#include <CRGBA.h>
#include <CVector.h>

#include <deque>

class Navigator;

// The navigation system in the world: a small glowing firefly. Flies ahead along the route, circles the target and otherwise stays with the player.
class Companion {
public:
    Companion(const Settings& settings, const Navigator& navigator) : m_settings(settings), m_navigator(navigator) {}

    // Call once per frame, after the game has moved everything. While it talks, it stays at a place on the screen.
    void Update(bool isTalking, Point talkingPlace);
    // Call while the game draws its effects.
    void Draw() const;

    // False while it is hidden or behind the camera.
    bool FindOnScreen(Point& place) const;
    CRGBA GetColour() const;

private:
    enum class Mood { Idle, Guiding, AtTarget };
    struct Goal {
        CVector position, velocity; // velocity in metres per second
    };
    struct TrailPoint {
        CVector position;
        float age; // in seconds
    };

    Mood ChooseMood() const;
    static float UsualLead();
    void MoveAlongRoute(float seconds);
    Goal FindGoal() const;
    Goal IdleGoal() const;
    Goal GuidingGoal() const;
    Goal TargetGoal() const;
    void Fly(float seconds);
    void FlyToScreen(float seconds, bool isTalking, Point place);
    float GetTalkPart() const;
    void UpdateColour(float seconds);
    void UpdateTrail(float seconds);
    void Turn(float seconds);
    void Glow() const;
    void DrawTrail() const;
    Pose GetPose() const;
    float GetSize() const;
    float SizeNearPlayer() const;

    const Settings& m_settings;
    const Navigator& m_navigator;

    bool m_isOut = false;
    float m_talk = 0;               // from 0, in the world, to 1, at its place on the screen
    Mood m_mood = Mood::Idle;
    // Along the route, in metres from its start:
    float m_along = 0;              // where it leads the player to right now
    float m_waitAt = 0;             // where it waits behind a corner, 0 for nowhere
    float m_alongSpeed = 0;         // its own speed on the way there
    bool m_isWaiting = false;       // or on the way there
    unsigned m_routeNumber = 0;     // the route these belong to
    float m_time = 0;               // seconds of flight, for bobbing and circling
    CVector m_position, m_velocity; // without the bobbing
    float m_heading = 0;            // in radians, as the game counts them
    float m_bank = 0;               // leans to the left, in radians
    float m_pitch = 0;              // nose up, in radians
    float m_flapping = 0;           // where in the wing beat it is, in radians
    CVector m_shown;                // with it
    CVector m_colour;               // red, green and blue from 0 to 255
    std::deque<TrailPoint> m_trail; // newest first
};
