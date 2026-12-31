#include "Companion.h"

#include "Flight.h"
#include "Navigator.h"
#include "ScopedRenderState.h"

#include <common.h>
#include <CCamera.h>
#include <CColModel.h>
#include <CCoronas.h>
#include <CCutsceneMgr.h>
#include <CGame.h>
#include <CPointLights.h>
#include <CTimer.h>
#include <CVehicle.h>
#include <CWorld.h>

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

// Distances in metres, times in seconds.
constexpr float STIFFNESS      = 5.0f;  // higher follows more tightly
constexpr float MAX_PULL       = 15.0f; // limits the speed on long ways
constexpr float LOST_DISTANCE  = 80.0f; // further from its goal than this, it appears there at once
constexpr float TARGET_NEAR    = 40.0f; // flies to the target from this distance on
constexpr float TARGET_LEFT    = 50.0f; // and comes back beyond this one

constexpr float LEAD_ON_FOOT   = 5.0f;
constexpr float LEAD_DRIVING   = 7.0f;  // plus the size of the vehicle
constexpr float LEAD_SECONDS   = 0.6f;  // plus the way driven in this time
constexpr float MAX_LEAD       = 40.0f;
constexpr float BEHIND_CORNER  = 20.0f; // waits this far behind a sharp corner until the player catches up
constexpr float CORNER_SPEED   = 15.0f; // metres per second faster than the player on the way there
constexpr float GUIDING_HEIGHT = 1.8f;  // above the ground
constexpr float SWAY           = 0.35f; // to both sides while guiding

constexpr float CIRCLE_RADIUS  = 1.1f;
constexpr float CIRCLE_SPEED   = 2.6f;  // radians per second
constexpr float CIRCLE_HEIGHT  = 0.9f;

constexpr float TRAIL_SECONDS  = 0.55f;
constexpr float TRAIL_LENGTH   = 7.0f;
constexpr float TRAIL_WIDTH    = 0.09f; // half of it, at the head
constexpr float TRAIL_SPACING  = 0.05f;
constexpr int   TRAIL_ALPHA    = 170;

constexpr float SMALL_SIZE     = 0.4f;  // part of the full size, close to the player
constexpr float SMALL_DISTANCE = 2.0f;  // up to here it is small
constexpr float FULL_DISTANCE  = 8.0f;  // and from here on it has its full size

constexpr float TALK_DISTANCE  = 2.5f;  // from the camera
constexpr float TALK_SIZE      = 0.3f;
constexpr float TALK_FLIGHT    = 0.7f;  // seconds to get there

constexpr float TURN_SPEED     = 7.0f;
constexpr float MAX_BANK       = 0.6f;  // radians
constexpr float MAX_PITCH      = 0.45f;
constexpr float MIN_FLIGHT     = 1.5f;  // metres per second. Slower, it does not look where it flies
constexpr float CALM_FLAPS     = 6.0f, FAST_FLAPS = 11.0f; // wing beats per second
constexpr float FULL_TURN      = 6.2831853f;

constexpr float COLOUR_SPEED   = 4.0f;
constexpr float SPEED_UNIT     = 50.0f; // the game counts speed in metres per 1/50 second

const CVector GREEN(150.0f, 255.0f, 70.0f), AMBER(255.0f, 150.0f, 30.0f), MAGENTA(255.0f, 40.0f, 170.0f);

CPhysical* FindPlayerBody() {
    if (CVehicle* vehicle = FindPlayerVehicle(-1, false)) return vehicle;
    return FindPlayerPed();
}

CVector GetVelocity(const CPhysical* body) { return body->m_vecMoveSpeed * SPEED_UNIT; }

// The camera's position and directions, scaled so that the edges of the screen are at -1 and 1 in a distance of 1 m.
struct View {
    CVector position, forward, right, up;
};

View GetView() {
    const RwMatrix& matrix = *RwFrameGetMatrix(RwCameraGetFrame(TheCamera.m_pRwCamera));
    const RwV2d& window = TheCamera.m_pRwCamera->viewWindow;
    const CVector forward(matrix.at.x, matrix.at.y, matrix.at.z), up(matrix.up.x, matrix.up.y, matrix.up.z);
    return { CVector(matrix.pos.x, matrix.pos.y, matrix.pos.z), forward, CVector::Cross(forward, up) * window.x, up * window.y };
}

CVector ScreenToWorld(Point place, float distance) {
    const View view = GetView();
    const float x = place.x / RsGlobal.maximumWidth * 2.0f - 1.0f, y = 1.0f - place.y / RsGlobal.maximumHeight * 2.0f;
    return view.position + (view.forward + view.right * x + view.up * y) * distance;
}

// The ground at or below a height. Falls back if there is none, or none loaded.
float FindGround(Point point, float from, float fallback) {
    bool isFound = false;
    const float ground = CWorld::FindGroundZFor3DCoord(point.x, point.y, from, &isFound, nullptr);
    return isFound ? ground : fallback;
}

} // namespace

void Companion::Update(bool isTalking, Point talkingPlace) {
    if (!m_settings.hasCompanion || !FindPlayerPed() || CCutsceneMgr::ms_running) {
        m_isOut = false;
        m_talk = 0;
        m_trail.clear();
        return;
    }
    const float seconds = std::clamp(CTimer::ms_fTimeStep / SPEED_UNIT, 0.0f, 0.1f);
    m_time += seconds;
    m_mood = ChooseMood();
    MoveAlongRoute(seconds);
    Fly(seconds);
    FlyToScreen(seconds, isTalking, talkingPlace);
    Turn(seconds);
    UpdateColour(seconds);
    UpdateTrail(seconds);
    Glow();
}

Companion::Mood Companion::ChooseMood() const {
    // Inside buildings, the route is outside and somewhere else.
    if (!m_navigator.HasTarget() || CGame::currArea != 0) return Mood::Idle;
    const CVector target = m_navigator.GetTarget();
    const float distance = Distance(m_navigator.GetPlayer(), { target.x, target.y });
    return distance < (m_mood == Mood::AtTarget ? TARGET_LEFT : TARGET_NEAR) ? Mood::AtTarget : Mood::Guiding;
}

Companion::Goal Companion::FindGoal() const {
    switch (m_mood) {
    case Mood::Guiding:  return GuidingGoal();
    case Mood::AtTarget: return TargetGoal();
    default:             return IdleGoal();
    }
}

// Beside the player's head, or above the front of the vehicle.
Companion::Goal Companion::IdleGoal() const {
    CPhysical* body = FindPlayerBody();
    const CVector velocity = GetVelocity(body);
    CVector offset(0.0f, 0.0f, 1.0f);
    if (body == FindPlayerPed()) {
        const float heading = body->GetHeading();
        const CVector right(std::cos(heading), std::sin(heading), 0.0f), forward(-right.y, right.x, 0.0f);
        offset += right * 0.7f + forward * 0.25f;
    } else if (const CColModel* shape = body->GetColModel()) {
        offset.z = shape->m_boundBox.m_vecMax.z + 0.6f;
    }
    return { body->GetPosition() + offset, velocity };
}

// The faster the player, the further ahead.
float Companion::UsualLead() {
    CPhysical* body = FindPlayerBody();
    const float speed = GetVelocity(body).Magnitude2D();
    float lead = LEAD_ON_FOOT + speed * 0.3f;
    if (body != FindPlayerPed()) {
        const CColModel* shape = body->GetColModel();
        lead = LEAD_DRIVING + (shape ? shape->m_boundSphere.m_fRadius : 0.0f) + speed * LEAD_SECONDS;
    }
    return std::min(lead, MAX_LEAD);
}

// Once it reaches a corner it flies on behind it, and stays there until its usual place is further ahead.
// Remembers where it waits, because the usual lead shrinks when the player brakes for the corner.
void Companion::MoveAlongRoute(float seconds) {
    const float usual = m_navigator.GetProgress() + UsualLead();
    const bool isNewRoute = m_routeNumber != m_navigator.GetRouteNumber();
    if (isNewRoute || m_mood != Mood::Guiding) m_waitAt = 0;
    m_routeNumber = m_navigator.GetRouteNumber();
    if (m_mood == Mood::Guiding)
        for (const float corner : m_navigator.GetCorners())
            if (corner > m_navigator.GetProgress() && corner <= usual) m_waitAt = std::max(m_waitAt, corner + BEHIND_CORNER);

    const bool wasWaiting = m_isWaiting && !isNewRoute;
    m_isWaiting = m_waitAt > usual;
    m_alongSpeed = 0;
    if (!m_isWaiting) {
        m_along = usual;
        return;
    }
    if (!wasWaiting) m_along = usual;
    if (m_along >= m_waitAt) return;
    // Along the route instead of straight to the place, so that the player sees which way it turns.
    m_alongSpeed = GetVelocity(FindPlayerBody()).Magnitude2D() + CORNER_SPEED;
    m_along = std::min(m_along + m_alongSpeed * seconds, m_waitAt);
}

Companion::Goal Companion::GuidingGoal() const {
    CPhysical* body = FindPlayerBody();
    const CVector position = body->GetPosition(), velocity = GetVelocity(body);
    const float lead = std::max(m_along - m_navigator.GetProgress(), 0.0f);
    const PathSpot spot = m_navigator.LookAhead(lead);
    const float sway = std::sin(m_time * 2.3f) * SWAY;
    Goal goal;
    goal.position.x = spot.position.x - spot.direction.y * sway;
    goal.position.y = spot.position.y + spot.direction.x * sway;
    if (m_navigator.IsDirect()) {
        goal.position.z = position.z + 1.5f;
    } else {
        // Starting just above the player's height finds the bridge the player is on, and not the one above.
        const float ground = FindGround(spot.position, position.z + 2.0f + lead * 0.25f, position.z - 1.0f);
        goal.position.z = std::max(ground, position.z - 1.0f - lead * 0.5f) + GUIDING_HEIGHT;
    }
    // It moves along the route as fast as the player does, but in the direction the route has there.
    // Around a corner it has its own speed, and none while it waits.
    const float along = m_isWaiting ? m_alongSpeed : velocity.x * spot.startDirection.x + velocity.y * spot.startDirection.y;
    goal.velocity = CVector(spot.direction.x * along, spot.direction.y * along, m_isWaiting ? 0.0f : velocity.z);
    return goal;
}

Companion::Goal Companion::TargetGoal() const {
    CVector centre = m_navigator.GetTarget();
    // A marker set by hand has no useful height.
    if (!m_navigator.IsTargetHeightKnown()) {
        const float height = FindPlayerBody()->GetPosition().z;
        centre.z = FindGround({ centre.x, centre.y }, height + 20.0f, height - 1.0f);
    }
    const float angle = m_time * CIRCLE_SPEED;
    const CVector outward(std::cos(angle), std::sin(angle), 0.0f);
    const float speed = CIRCLE_RADIUS * CIRCLE_SPEED;
    return { centre + outward * CIRCLE_RADIUS + CVector(0.0f, 0.0f, CIRCLE_HEIGHT),
             CVector(-outward.y * speed, outward.x * speed, 0.0f) };
}

void Companion::Fly(float seconds) {
    const Goal goal = FindGoal();
    if (!m_isOut || (goal.position - m_position).Magnitude() > LOST_DISTANCE) {
        m_position = goal.position;
        m_velocity = goal.velocity;
        m_trail.clear();
        m_heading = FindPlayerBody()->GetHeading();
        m_isOut = true;
    }
    FollowGoal(m_position, m_velocity, goal.position, goal.velocity, STIFFNESS, MAX_PULL, seconds);
    // Speeds that do not divide evenly, so that the movement does not visibly repeat.
    m_shown = m_position + CVector(std::sin(m_time * 1.7f) * 0.08f, std::sin(m_time * 2.1f + 1.0f) * 0.08f,
                                   std::sin(m_time * 3.1f) * 0.12f);
}

// Its place in the world is still updated, so that it can fly back there.
void Companion::FlyToScreen(float seconds, bool isTalking, Point place) {
    m_talk = std::clamp(m_talk + (isTalking ? seconds : -seconds) / TALK_FLIGHT, 0.0f, 1.0f);
    if (m_talk <= 0) return;
    CVector goal = ScreenToWorld(place, TALK_DISTANCE);
    goal.z += std::sin(m_time * 3.1f) * 0.02f;
    m_shown += (goal - m_shown) * GetTalkPart();
}

// Starts and ends gently.
float Companion::GetTalkPart() const { return m_talk * m_talk * (3.0f - 2.0f * m_talk); }

bool Companion::FindOnScreen(Point& place) const {
    if (!m_isOut) return false;
    const View view = GetView();
    const CVector way = m_shown - view.position;
    const float distance = CVector::Dot(way, view.forward);
    if (distance < 0.1f) return false;
    const float x = CVector::Dot(way, view.right) / view.right.MagnitudeSqr() / distance;
    const float y = CVector::Dot(way, view.up) / view.up.MagnitudeSqr() / distance;
    place = { (x + 1.0f) * 0.5f * RsGlobal.maximumWidth, (1.0f - y) * 0.5f * RsGlobal.maximumHeight };
    return true;
}

CRGBA Companion::GetColour() const {
    return CRGBA(static_cast<unsigned char>(m_colour.x), static_cast<unsigned char>(m_colour.y),
                 static_cast<unsigned char>(m_colour.z), 255);
}

// Looks where it flies. While it hovers, it looks where the player looks, and at the player while it waits.
void Companion::Turn(float seconds) {
    CPhysical* body = FindPlayerBody();
    const float speed = m_velocity.Magnitude2D();
    float wanted = body->GetHeading();
    if (m_talk > 0) {
        const CVector way = TheCamera.GetPosition() - m_shown;
        wanted = std::atan2(-way.x, way.y);
    } else if (speed > MIN_FLIGHT) {
        wanted = std::atan2(-m_velocity.x, m_velocity.y);
    } else if (m_isWaiting) {
        const CVector way = body->GetPosition() - m_position;
        wanted = std::atan2(-way.x, way.y);
    }
    const float turn = std::remainder(wanted - m_heading, FULL_TURN);
    m_heading = std::remainder(m_heading + turn * std::min(seconds * TURN_SPEED, 1.0f), FULL_TURN);

    const float soft = std::min(seconds * TURN_SPEED, 1.0f);
    m_bank += (std::clamp(turn, -MAX_BANK, MAX_BANK) - m_bank) * soft;
    m_pitch += (std::clamp(m_velocity.z * 0.06f, -MAX_PITCH, MAX_PITCH) - m_pitch) * soft;
    const float beats = CALM_FLAPS + (FAST_FLAPS - CALM_FLAPS) * std::min(speed / 10.0f, 1.0f);
    m_flapping = std::fmod(m_flapping + seconds * beats * FULL_TURN, FULL_TURN);
}

Pose Companion::GetPose() const {
    const CVector level(std::cos(m_heading), std::sin(m_heading), 0.0f), ahead(-level.y, level.x, 0.0f), above(0.0f, 0.0f, 1.0f);
    Pose pose;
    pose.position = m_shown;
    pose.forward = ahead * std::cos(m_pitch) + above * std::sin(m_pitch);
    const CVector up = above * std::cos(m_pitch) - ahead * std::sin(m_pitch);
    pose.right = level * std::cos(m_bank) + up * std::sin(m_bank);
    pose.up = up * std::cos(m_bank) - level * std::sin(m_bank);
    pose.size = GetSize();
    pose.flap = std::sin(m_flapping);
    pose.colour = m_colour;
    return pose;
}

void Companion::Draw() const {
    if (!m_isOut || !FindPlayerPed()) return;
    DrawTrail();
    DrawWings(GetPose());
}

void Companion::UpdateColour(float seconds) {
    const CVector& wanted = m_mood == Mood::Guiding ? AMBER : m_mood == Mood::AtTarget ? MAGENTA : GREEN;
    m_colour += (wanted - m_colour) * std::min(seconds * COLOUR_SPEED, 1.0f);
}

void Companion::UpdateTrail(float seconds) {
    if (m_talk > 0) { // it moves with the camera then
        m_trail.clear();
        return;
    }
    for (TrailPoint& point : m_trail) point.age += seconds;
    while (!m_trail.empty() && m_trail.back().age > TRAIL_SECONDS) m_trail.pop_back();
    if (m_trail.empty() || (m_shown - m_trail.front().position).Magnitude() > TRAIL_SPACING)
        m_trail.push_front({ m_shown, 0.0f });
}

// Grows evenly between the two distances.
float Companion::SizeNearPlayer() const {
    const float distance = (FindPlayerBody()->GetPosition() - m_position).Magnitude();
    const float part = std::clamp((distance - SMALL_DISTANCE) / (FULL_DISTANCE - SMALL_DISTANCE), 0.0f, 1.0f);
    return SMALL_SIZE + (1.0f - SMALL_SIZE) * part;
}

// Also grows a little with the distance to the camera, to stay visible ahead of a fast car.
float Companion::GetSize() const {
    const float distance = (TheCamera.GetPosition() - m_shown).Magnitude();
    const float size = std::clamp(distance / 10.0f, 1.0f, 2.5f) * SizeNearPlayer();
    return size + (TALK_SIZE - size) * GetTalkPart();
}

void Companion::Glow() const {
    const auto red = static_cast<unsigned char>(m_colour.x), green = static_cast<unsigned char>(m_colour.y),
               blue = static_cast<unsigned char>(m_colour.z);
    const Pose pose = GetPose();
    const float size = pose.size * (1.0f + 0.12f * std::sin(m_time * 7.0f));
    // The game tells its coronas apart by a number. Addresses inside this object are not used by anything else.
    const auto add = [&](const void* id, unsigned char r, unsigned char g, unsigned char b, float radius) {
        CCoronas::RegisterCorona(reinterpret_cast<unsigned>(id), nullptr, r, g, b, 255, m_shown, radius, 200.0f,
                                 CORONATYPE_SHINYSTAR, FLARETYPE_NONE, false, false, 0, 0.0f, false, 0.3f, 0, 15.0f, false, false);
    };
    add(&m_position, red, green, blue, 0.55f * size);
    add(&m_shown, 255, 255, 255, 0.16f * size);
    CPointLights::AddLight(PLTYPE_POINTLIGHT, m_shown, CVector(0.0f, 0.0f, 0.0f), 6.0f,
                           m_colour.x / 255.0f, m_colour.y / 255.0f, m_colour.z / 255.0f, 0, false, nullptr);
}

// A ribbon that always turns its flat side to the camera, and gets thinner and fainter towards its end.
void Companion::DrawTrail() const {
    if (m_trail.empty()) return;
    const float width = TRAIL_WIDTH * SizeNearPlayer();
    std::vector<RwIm3DVertex> vertices;
    const CVector camera = TheCamera.GetPosition();
    const auto addPair = [&](const CVector& position, const CVector& along, float strength) {
        CVector side = CVector::Cross(along, camera - position);
        const float length = side.Magnitude();
        side = length > 0.0001f ? side * (width * strength / length) : CVector(0.0f, 0.0f, 0.0f);
        for (const float sign : { 1.0f, -1.0f }) {
            const CVector corner = position + side * sign;
            RwIm3DVertex vertex{};
            RwIm3DVertexSetPos(&vertex, corner.x, corner.y, corner.z);
            RwIm3DVertexSetRGBA(&vertex, static_cast<unsigned char>(m_colour.x), static_cast<unsigned char>(m_colour.y),
                                static_cast<unsigned char>(m_colour.z), static_cast<unsigned char>(TRAIL_ALPHA * strength));
            vertices.push_back(vertex);
        }
    };
    addPair(m_shown, m_shown - m_trail.front().position, 1.0f);
    CVector previous = m_shown;
    float way = 0;
    for (const TrailPoint& point : m_trail) {
        const CVector along = previous - point.position;
        const float length = along.Magnitude();
        if (length < 0.001f) continue;
        way += length;
        const float strength = std::min(1.0f - point.age / TRAIL_SECONDS, 1.0f - way / TRAIL_LENGTH);
        addPair(point.position, along, std::max(strength, 0.0f));
        if (strength <= 0) break;
        previous = point.position;
    }
    if (vertices.size() < 4) return;

    ScopedRenderState texture(rwRENDERSTATETEXTURERASTER, nullptr);
    ScopedRenderState depthTest(rwRENDERSTATEZTESTENABLE, reinterpret_cast<void*>(TRUE));
    ScopedRenderState depthWrite(rwRENDERSTATEZWRITEENABLE, reinterpret_cast<void*>(FALSE));
    ScopedRenderState blending(rwRENDERSTATEVERTEXALPHAENABLE, reinterpret_cast<void*>(TRUE));
    ScopedRenderState sourceBlend(rwRENDERSTATESRCBLEND, reinterpret_cast<void*>(rwBLENDSRCALPHA));
    ScopedRenderState destBlend(rwRENDERSTATEDESTBLEND, reinterpret_cast<void*>(rwBLENDONE)); // adds light
    ScopedRenderState fog(rwRENDERSTATEFOGENABLE, reinterpret_cast<void*>(FALSE));
    ScopedRenderState culling(rwRENDERSTATECULLMODE, reinterpret_cast<void*>(rwCULLMODECULLNONE));
    ScopedRenderState alphaLimit(rwRENDERSTATEALPHATESTFUNCTIONREF, nullptr);
    if (RwIm3DTransform(vertices.data(), static_cast<unsigned>(vertices.size()), nullptr, 0)) {
        RwIm3DRenderPrimitive(rwPRIMTYPETRISTRIP);
        RwIm3DEnd();
    }
}
