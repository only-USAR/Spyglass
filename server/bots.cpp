// Pilot bots. A bot is a player without a client: mp/_bots.nut decides what it does,
// this file turns that into the input of a normal player: route, jumps, view and buttons.
#include "nav.h"
#include "script.h"

// Offsets in the original server and in a player
enum { THINK = 0x85B6D0, HELPER = 0x108F998, TIME_BASE = 0x7DEB40, COPY = 0x51B240, LOCK_POINTS = 0x8C5CA0, LAST_COMMAND = 0x18E0, FIX_ANGLE = 0x1400, TOUCH = 0x6AD020, GLOBALS = 0x108F808, FLAGS = 0x170, PARENT = 0x1D0, SPEED = 0x308, DEAD = 0x369, WALLRUN = 0x1AAC };
enum { TEAM = 0x484, ORIGIN = 0x2F0, MOVED = 0x168, FIND_ORIGIN = 0x6982F0, PUT = 0x69D840 };                 // position; bit 11 of MOVED = has to be recalculated first
enum { EYES = 0x448 / 8, VIEW = 0x450 / 8, MIDDLE = 0x4E0 / 8, IS_TITAN = 0x2B8 / 8, RUN = 0xE40 / 8 };         // virtual functions
enum { SLIDES = 0x1B58 };                                                                   // zipline state: 1 = grabbing it, 2 = sliding
enum { ATTACK = 1, LEAP = 2, USE = 0x20, SPRINT = 0x20000, ZOOM = 0x80000, DASH = 0x20000000 };             // buttons

static const char* names[] = { "Vex", "Rook", "Marlowe", "Sable", "Kestrel", "Dutch", "Juno", "Hollis", "Tamsin", "Brick", "Ozark", "Wren", "Cass", "Ledger", "Nico" };

static float now() { return at<float>(at<u8*>(server, GLOBALS), 0x10); }
static float frameTime() { return at<float>(at<u8*>(server, GLOBALS), 0x1C); }
static float chance() { return rand() / (float)RAND_MAX; }
static float wrap(float a) { a = fmodf(a + 180, 360); return a < 0 ? a + 180 : a - 180; }
static Vec flat(const Vec& v) { float l = v.flat(); return l > 1e-3f ? Vec{ v.x / l, v.y / l, 0 } : Vec{}; }
static Vec originOf(void* e) { if (at<u32>(e, MOVED) >> 11 & 1) ((void (*)(void*))(server + FIND_ORIGIN))(e); return at<Vec>(e, ORIGIN); }
static bool walling(void* player) { return at<float>(player, WALLRUN) < 1; }
static Vec eyesOf(void* e) { Vec v; call(e, EYES, &v); return v; }

// Difficulty: the range of skill of enemy pilots. Bots on the side of the player are always normal
static struct Range { float low, high; } normal = { .35f, .9f }, enemies = normal; static int side;

static struct Bot {
    void* player; float skill, talent; u32 taste; bool alive, titan, trained;                              // skill = talent within the range of the difficulty
    std::vector<Step> path; size_t step; Vec asked, goal; float close, planned, eased; bool going, lost;           // route
    Vec last, trap, camp, escape, face; float stuck, camped, leapt, hop, escaping; int tries; bool second;
    Rope rope; size_t slides; bool slid;                                                                    // zipline in use
    Edge edge; size_t climbs; float back;                                                                   // edge to climb; end of the run-up
    Vec wall; float wallNext, wallSince, wallTime; enum { FREE, TOWARDS, JUMPED, ALONG } run;                     // wallrun: normal of the wall, distance to it
    float pitch, yaw, pitchSpeed, yawSpeed; Vec look; u32 watched; float height, shot; int gaze;            // view; gaze: 0 = along the route, 1 = at a point, 2 = at an entity
    float errorPitch, errorYaw, errorUntil, onSince; bool on;
    float burst, pause, trigger; bool firing; int hold, tap; bool leap;                                     // bursts and buttons
    Vec entry; float glance, aside;                                                                                // guarded approach; time and side of the next glance
    int smart; struct Lock { int target; u32 points; float until; } locks[8];                               // smart weapon and its locks
} all[32];
static Bot& of(void* player) { return all[at<u16>(player, 0x45C) & 31]; }

// The command a game client would send: view, buttons, the two server times it interpolates between, targets of the smart weapon
static void press(void* player, float* view, float forward, float side, int buttons) {
    static int number; Bot& b = of(player); u8 cmd[0x134] = {}, *g = at<u8*>(server, GLOBALS); int tick = at<int>(g, 0x24); float time = now(), frame = frameTime(); Vec before = originOf(player);
    at<int>(cmd, 0) = ++number; at<int>(cmd, 4) = tick; at<float>(cmd, 8) = time; at<int>(cmd, 0x4C) = rand(); at<float>(cmd, 0xA0) = frame;
    memcpy(cmd + 0xC, view, 12); memcpy(cmd + 0x28, view, 12);
    at<float>(cmd, 0x34) = forward; at<float>(cmd, 0x38) = side; at<int>(cmd, 0x40) = buttons;
    at<int>(cmd, 0x98) = tick - 2; at<int>(cmd, 0x9C) = tick - 1;
    int* seen = (int*)(cmd + 0xA4), count = 0; seen[0] = b.smart;
    for (Bot::Lock& l : b.locks) if (l.until > time) seen[2 + count] = l.target, seen[10 + count] = l.points, seen[1] = ++count;

    void* helper = at<void*>(server, HELPER);
    ((void (*)(void*, float))(server + TIME_BASE))(player, time);
    call(helper, 1, player); call(player, RUN, cmd, helper);
    ((void (*)(void*, void*))(server + COPY))((u8*)player + LAST_COMMAND, cmd);
    at<int>(player, FIX_ANGLE) = 0; at<float>(g, 0x10) = time; at<float>(g, 0x1C) = frame;
    if ((originOf(player) - before).length() > .03f) ((void (*)(void*, Vec*))(server + TOUCH))(player, &before);     // touch triggers; for real players the engine does this
}

static void plan(Bot& b, const Vec& me) {
    b.planned = now(); b.taste += (u32)(chance() * 3); b.second = false; b.climbs = b.slides = 0;
    const Kind kind = b.titan ? TITAN : PILOT; b.lost = !route(me, b.goal, b.taste, kind, b.path);
    if (!b.lost && (b.path.back().at - me).length() < (b.titan ? 90 : 40)) b.lost = true, b.path.clear();       // as near as it gets
    b.step = b.path.size() > 1 && straight(me, b.path[1].at, kind);
}
static float ahead(Bot& b, const Vec& me, const Vec& dir) {                     // length of the route in this direction
    Vec p = me; float far_ = 0;
    for (size_t i = b.step; i < b.path.size() && far_ < 1000; i++) {
        Vec d = b.path[i].at - p; if (b.path[i].way != WALK || flat(d).dot(dir) < .86f) break;
        far_ += d.flat(); p = b.path[i].at;
    }
    return far_;
}
static Vec further(Bot& b, const Vec& me, float far_) {                          // direction to a point further along the route
    size_t i = b.step; while (i + 1 < b.path.size() && (b.path[i].at - me).flat() < far_) i++;
    return flat(b.path[i].at - me);
}
static bool wallBeside(const Vec& me, const Vec& dir, Vec& normal) {            // long, high wall on the left or right
    int first = rand() & 1 ? 1 : -1;
    for (int side : { first, -first }) {
        Vec out = Vec{ dir.y * side, -dir.x * side, 0 } * 200; Hit h[3]; int good = 0;
        for (Vec at_ : { dir * 200 + Vec{ 0, 0, 70 }, dir * 500 + Vec{ 0, 0, 90 }, dir * 350 + Vec{ 0, 0, 150 } }) {
            h[good] = trace(me + at_, me + at_ + out, {}, {});
            if (h[good].fraction == 1 || h[good].inside || fabsf(h[good].normal.z) > .15f || fabsf(h[good].normal.dot(dir)) > .3f || h[good].normal.dot(h[0].normal) < .95f) break;
            if (++good == 3) { normal = h[0].normal; return true; }
        }
    }
    return false;
}

static Vec climb(Bot& b, const Vec& me, const Vec& speed, bool ground, const Vec& to) {        // climb: move below the edge, jump up, pull in
    float t = now(); if (b.climbs != b.step) b.climbs = b.step, b.edge = edgeOf(b.path[b.step - 1].at, to), b.back = t + 1.2f;
    const Vec in = b.edge.in; const bool hangs = b.edge.hangs;
    Vec d = b.edge.column - me; float off = d.flat(); bool wall = walling(b.player); b.face = in;
    const bool tall = !hangs && to.z - b.path[b.step - 1].at.z > 190;           // tall wall: run-up, both jumps, climb, push off, second jump
    if (ground) {
        b.second = false;
        if (tall && t < b.back) { if (off < 200 && t > b.back - 1.2f) return in * -1; b.back = 0; }
        if (t > b.leapt + .35f && (hangs ? off < 14 && speed.flat() < 100 : off < (tall ? 190 : 110) && (speed.dot(in) > (tall ? 230 : 150) || off < 30))) b.leap = true, b.leapt = t;
        return hangs ? flat(d) * min(off / 70, 1.f) : off > 6 ? flat(d) : in;
    }
    if (t > b.leapt + .22f && speed.z < (wall ? 50 : 70) && (wall || !b.second)) b.leap = true, b.second = !wall, b.leapt = t;
    return !hangs || me.z + 72 > to.z - 10 && off < 24 ? in : flat(d) * min(off / 20, 1.f);
}

static Vec slide(Bot& b, const Vec& me, bool ground, const Vec& to) {           // zipline: jump and grab it, look along it, let go above the destination
    float t = now(); Vec from = b.path[b.step - 1].at; if (b.slides != b.step) b.slides = b.step, b.slid = false, b.back = t + 4, b.rope = ropeOf(from, to);
    Vec along = flat(b.rope.end - b.rope.grip), d = b.rope.grip - eyesOf(b.player); b.face = along;
    if (at<int>(b.player, SLIDES)) {
        b.slid = true; b.stuck = t; if ((b.rope.end - me).flat() < 130 && t > b.leapt + .3f) b.leap = true, b.leapt = t;
        return {};
    }
    if (b.slid) { b.face = {}; return flat(to - me); }
    if (t > b.back) { avoid(from, to); b.path.clear(); return {}; }
    float yaw = b.yaw * .0174533f; b.stuck = t;
    if (d.length() < 115 && along.dot({ cosf(yaw), sinf(yaw), 0 }) > .3f) b.tap |= fmodf(t, .3f) < .1f ? USE : 0;
    if (ground) b.second = false;
    if (d.length() > 100 && d.flat() < 90 && (ground ? t > b.leapt + .5f : !b.second && t > b.leapt + .22f && at<Vec>(b.player, SPEED).z < 70)) b.second = !ground, b.leap = true, b.leapt = t;
    return d.flat() > 20 ? flat(d) * min(d.flat() / 60, 1.f) : Vec{};
}

static Vec walk(Bot& b, bool ground) {                                          // horizontal movement direction
    Vec me = originOf(b.player), speed = at<Vec>(b.player, SPEED); float t = now();
    b.face = {};
    if (at<int>(b.player, SLIDES)) { if (!b.path.empty() && b.path[b.step].way == SLIDE) return slide(b, me, ground, b.path[b.step].at); b.stuck = t; return {}; }      // otherwise wait for the end of the zipline
    if (!b.going || (me - b.camp).length() > 150) b.camp = me, b.camped = t;
    if (!b.going) return {};
    if ((b.goal - me).flat() < b.close && fabsf(b.goal.z - me.z) < 90) { b.going = false; b.path.clear(); return {}; }
    if (b.path.empty() && t > b.planned + .7f) plan(b, me);
    if (b.path.empty()) return {};

    while (b.step + 1 < b.path.size()) {                                        // waypoint reached?
        const Vec &p = b.path[b.step].at, &n = b.path[b.step + 1].at; const bool onFoot = b.path[b.step + 1].way == WALK; Vec d = p - me; float near_ = b.titan ? 110.f : onFoot ? 60.f : 28.f;
        if (d.z > 50 || d.z < (ground ? -50 : -220) || d.flat() > near_ && !(onFoot && (n - p).dot(me - p) > 0 && d.flat() < 110)) break;
        if (ground && d.flat() > (b.titan ? 60 : 28) && onFoot && !straight(me, n, b.titan ? TITAN : PILOT)) break;       // corner not passed yet
        b.step++; b.second = false;
    }
    if (ground && t > b.eased) {                                                // shortcut to a later waypoint
        b.eased = t + .2f + .2f * chance();
        if (b.step + 1 < b.path.size() && b.path[b.step].way == WALK && b.path[b.step + 1].way == WALK && straight(me, b.path[b.step + 1].at, b.titan ? TITAN : PILOT)) b.step++;
    }
    const Step& s = b.path[b.step]; Vec d = s.at - me, dir = flat(d); float far_ = d.flat();
    if (far_ < 24 && b.step + 1 == b.path.size()) { b.path.clear(); return {}; }

    if (t < b.escaping) { if (ground && !b.titan && t > b.leapt + .4f) b.leap = true, b.leapt = t; b.stuck = t; return b.escape; }
    if ((me - b.last).length() > 22) b.last = me, b.stuck = t;                  // stuck: jump, then another route, then a random one
    if (t > b.stuck + 1.8f || t > b.camped + 5 && b.gaze != 2) {
        float a = chance() * 6.283f; b.tries = (me - b.trap).length() < 200 ? b.tries + (t > b.stuck + 1.8f ? 1 : 2) : 0; b.trap = me;
        if (b.tries) b.escape = { cosf(a), sinf(a), 0 }, b.escaping = t + .5f + chance();
        if (Vec out; b.tries > 3 && foothold(me, b.titan ? TITAN : PILOT, out)) ((void (*)(void*, Vec*))(server + PUT))(b.player, &out), b.tries = 0;       // enclosed by geometry: move to the nearest free position
        avoid(b.step ? b.path[b.step - 1].at : me, s.at); b.path.clear(); b.stuck = b.camped = t; return {};
    }
    if (s.way == SLIDE) { b.run = Bot::FREE; return slide(b, me, ground, s.at); }
    if (ground && (d.z > 230 || t > b.planned + 6 && b.path.size() > 6 && s.way == WALK)) { plan(b, me); return dir; }      // fell off the route, or time for a new one
    if (!b.titan && s.way == CLIMB && d.z > 30) { b.run = Bot::FREE; return climb(b, me, speed, ground, s.at); }
    if (b.titan) return t > b.stuck + .8f ? b.taste & 1 ? Vec{ dir.y, -dir.x, 0 } : Vec{ -dir.y, dir.x, 0 } : dir;     // step around an obstacle

    if (b.run >= Bot::JUMPED && walling(b.player)) {              // wallrun: jump off at a turn or before it ends
        if (b.run != Bot::ALONG) b.run = Bot::ALONG, b.wallSince = t;
        Vec on = further(b, me, 350), along = flat(on - b.wall * on.dot(b.wall));
        if (t > b.leapt + .3f && (t > b.wallSince + b.wallTime || along.dot(on) < .6f || speed.flat() < 120)) b.leap = true, b.leapt = t, b.second = false;
        return flat(along - b.wall * .15f);
    }
    if (b.run == Bot::TOWARDS) {                                                   // run to the wall, then jump on it
        Hit h = trace(me + Vec{ 0, 0, 60 }, me + Vec{ 0, 0, 60 } - b.wall * 260, {}, {});
        if (!ground || t > b.wallNext || h.fraction == 1) b.run = Bot::FREE;
        else {
            if (h.fraction * 260 < 75 && speed.dot(b.wall) < -50) b.leap = true, b.leapt = t, b.run = Bot::JUMPED;
            return flat(dir - b.wall * .8f);
        }
    }
    if (b.run == Bot::ALONG || b.run == Bot::JUMPED && ground && t > b.leapt + .2f) {
        b.run = Bot::FREE; b.wallNext = t + 1;
    }
    if (ground) {
        b.second = false;
        float run = speed.dot(dir); Vec next = me + dir * 45; bool off_ = s.way == JUMP && trace(next + Vec{ 0, 0, 20 }, next - Vec{ 0, 0, 50 }, {}, {}).fraction == 1;       // ledge ahead
        bool wantUp = s.way == CLIMB || s.way == JUMP && (d.z > 30 && far_ < (b.step + 1 == b.path.size() ? 150 : 330) || off_);       // into the evacuation ship: jump from the ledge
        if (wantUp && t > b.leapt + .35f && (run > 160 || far_ < 90 || t > b.stuck + .5f)) b.leap = true;
        else if (t > b.stuck + .8f && t > b.leapt + .6f) b.leap = true;
        else if (s.way == WALK && run > 220 && b.gaze != 2 && t > b.wallNext) {
            b.wallNext = t + .35f; float way = ahead(b, me, dir);
            if (way > 500 && wallBeside(me, dir, b.wall)) b.run = Bot::TOWARDS, b.wallTime = .8f + chance() * .8f, b.wallNext = t + 1.5f;
            else if (way > 380 && t > b.hop) b.leap = true, b.hop = t + 2 + chance() * 6;
        }
        if (b.leap) b.leapt = t;
    } else if (t > b.leapt + .22f && speed.z < 70) {
        float fall = d.z < 0 ? sqrtf(-d.z / 375) : .1f;
        if (!b.second && (d.z > 4 && far_ < 330 || s.way == JUMP && far_ > max(speed.flat(), 200.f) * fall + 40)) b.leap = true, b.second = true, b.leapt = t;      // second jump: target is higher or the gap is wide
    }
    return b.run == Bot::JUMPED ? flat(dir - b.wall * .8f) : dir;
}

static void turn(float& angle, float& speed, float target, float gain, float limit, float dt) {
    float want = wrap(target - angle) * gain; want = want > limit ? limit : want < -limit ? -limit : want;
    float push = 9000 * dt, d = want - speed; speed += d > push ? push : d < -push ? -push : d; angle = wrap(angle + speed * dt);
}

static void see(Bot& b, const Vec& dir, float dt) {
    Vec eyes = eyesOf(b.player), to; float limit = (b.titan ? 260 : 460) + 260 * b.skill, gain = 6 + 5 * b.skill, t = now(), missPitch = 0, missYaw = 0;
    void* who = b.gaze == 2 ? entity(b.watched) : nullptr;
    if (who) {
        Vec feet = originOf(who), head = eyesOf(who), move = at<Vec>(who, SPEED); to = feet + (head - feet) * b.height - eyes;
        if (b.height < 0) { Vec middle; call(who, MIDDLE, &middle); to = middle - eyes; }
        if (b.shot > 1) to = to + move * min(to.length() / b.shot, 1.2f);       // lead the target by the flight time of the projectile
        if (t > b.errorUntil) {                                                 // aim error: larger for fast targets, smaller while tracking
            float far_ = to.length() + 1, worse = 1 - b.skill, held = b.on ? t - b.onSince : 0; Vec line = to * (1 / far_), slide = move - at<Vec>(b.player, SPEED);
            float swing = (slide - line * slide.dot(line)).length() / far_ * 57.3f;
            float miss = .4f + (.8f + 3.2f * worse) / (1 + held * (.8f + 1.4f * b.skill)) + swing * (.025f + .055f * worse);
            b.errorPitch = (chance() - .5f) * miss; b.errorYaw = (chance() - .5f) * 2 * miss; b.errorUntil = t + .15f + chance() * .3f;
        }
        missPitch = b.errorPitch; missYaw = b.errorYaw;
    } else if (b.face.x || b.face.y) to = b.face + Vec{ 0, 0, .5f }, limit = 400;
    else if (b.gaze == 1) to = b.look - eyes;
    else if (b.going && !b.path.empty()) {                                      // look ahead along the route
        Vec p = b.path[b.step].at; for (size_t i = b.step; i < b.path.size() && (p - eyes).flat() < (b.titan ? 600 : 260); i++) p = b.path[i].at;
        if (t > b.glance) b.aside = b.aside || chance() < .4f ? 0 : (chance() < .5f ? -1 : 1) * (.4f + .5f * chance()), b.glance = t + (b.aside ? .3f + .4f * chance() : 1.5f + 3 * chance());       // random glance to the side
        to = p + Vec{ 0, 0, b.titan ? 185.f : 56.f } - eyes; if (b.aside) to = to + Vec{ -to.y, to.x, 0 } * b.aside; gain = 5; limit = b.titan ? 200.f : 320.f; if (to.flat() < 40) to = dir;
    } else to = { cosf(b.yaw * .0174533f), sinf(b.yaw * .0174533f), 0 };
    if (to.dot(to) < 1e-6f) return;
    float yaw = atan2f(to.y, to.x) * 57.29578f + missYaw, pitch = -atan2f(to.z, to.flat()) * 57.29578f + missPitch;
    if (entity(at<u32>(b.player, PARENT))) { Vec v; call(b.player, VIEW, &v); yaw = b.yaw + wrap(yaw - v.y); pitch = b.pitch + wrap(pitch - v.x); }       // riding a Titan: angles are relative to it
    turn(b.yaw, b.yawSpeed, yaw, gain, limit, dt); turn(b.pitch, b.pitchSpeed, pitch, gain, limit * .6f, dt);
    float off = sqrtf(wrap(yaw - b.yaw) * wrap(yaw - b.yaw) + wrap(pitch - b.pitch) * wrap(pitch - b.pitch));
    bool on = b.gaze && off < (b.burst < .1f && b.pause > .4f ? .3f : 1.1f) + 800 / (to.length() + 1); if (on && !b.on) b.onSince = t; b.on = on;     // crosshair is close enough to the target
}

static void think(void* player) {
    Bot& b = of(player); float dt = frameTime(), t = now();
    if (b.player != player) { b = {}; b.player = player; b.talent = chance(); b.taste = rand(); }
    if (!b.trained) { Range r = side > 1 && at<int>(player, TEAM) != side ? enemies : normal; b.skill = r.low + (r.high - r.low) * b.talent; }
    if (at<u8>(player, DEAD)) { b.alive = b.going = false; b.path.clear(); b.gaze = b.hold = b.tap = 0; b.burst = 0; float v[3] = { 0, b.yaw, 0 }; press(player, v, 0, 0, 0); return; }
    bool titan = call<bool>(player, IS_TITAN); As as(titan ? TITAN : PILOT);
    if (!b.alive || titan != b.titan) { b.alive = true; b.titan = titan; b.path.clear(); b.planned = 0; b.stuck = t; Vec v; call(player, VIEW, &v); b.pitch = v.x; b.yaw = v.y; b.pitchSpeed = b.yawSpeed = 0; }
    int buttons = b.hold | b.tap; b.tap = 0;
    bool ground = at<u32>(player, FLAGS) & 1 && !walling(player); b.leap = false;       // the ground flag is also set while wallrunning
    Vec dir = walk(b, ground);
    see(b, dir, dt);

    if (b.burst > 0 && b.on || b.firing && t < b.trigger) {                     // trigger = end of the burst or of the pause
        if (t >= b.trigger) b.firing = !b.firing, b.trigger = t + (b.firing ? b.burst * (.7f + .6f * chance()) : b.pause * (.7f + .6f * chance()));
        if (b.firing) buttons |= ATTACK;
    } else b.firing = false;

    float y = b.yaw * .0174533f; Vec front = { cosf(y), sinf(y), 0 }, right = { sinf(y), -cosf(y), 0 };
    float forward = dir.dot(front), side = dir.dot(right);
    if (forward > .6f && !b.firing && !(b.hold & ZOOM)) buttons |= SPRINT;
    if (b.leap) buttons |= LEAP;
    if (buttons & DASH) for (float far_ : { 200.f, 400.f, 600.f }) { Vec p = originOf(player) + dir * far_; if (trace(p + Vec{ 0, 0, 90 }, p - Vec{ 0, 0, 300 }, {}, {}).fraction == 1) buttons &= ~DASH; }       // no dash into a pit
    float view[3] = { b.pitch, b.yaw, 0 };
    press(player, view, forward, side, buttons);
}

// Script functions
#define BOT Bot& b = of(player)
#define ORDER BOT
bool botGo(void*, void* player, Value* a, int, Value*) {
    ORDER; Vec to = *(Vec*)a[0].v;
    if (!b.going || (to - b.asked).length() > 80) {
        b.asked = to; Hit floor = trace(to + Vec{ 0, 0, 10 }, to - Vec{ 0, 0, 250 }, {}, {}); if (floor.fraction < 1 && !floor.inside && *(float*)&a[1].v > 5) to.z = floor.at.z;       // close destination: its height counts
        if ((to - b.goal).length() > 160 || !b.going) b.path.clear(), b.planned = 0; b.goal = to; }
    b.close = *(float*)&a[1].v; b.going = true; return true;
}
static bool give(Value* r, int type, u64 v) { r->type = type; r->flags = 0; r->v = v; return true; }
bool botCover(void*, void* player, Value* a, int, Value* r) {
    BOT; Vec place; bool found = hide(originOf(player), *(Vec*)a[0].v, b.titan ? TITAN : PILOT, place);
    if (found) b.goal = place, b.close = 30, b.going = true, b.path.clear(), b.planned = 0;
    return give(r, tBool, found);
}
bool botPost(void*, void* player, Value* a, int, Value* r) {                      // move to a position that covers this place
    BOT; Vec place;
    bool found = post(*(Vec*)a[0].v, *(Vec*)a[1].v, *(float*)&a[2].v, rand(), place, b.entry);
    if (found) b.goal = b.asked = place, b.close = 18, b.going = true, b.path.clear(), b.planned = 0;
    return give(r, tBool, found);
}
bool botGuard(void*, void* player, Value*, int, Value*) {                       // watch the approach, with short glances to the side
    BOT; float t = now(); static Vec aside[32]; Vec& off = aside[at<u16>(player, 0x45C) & 31];
    if (t > b.glance) { bool away = off.dot(off) < 1 && chance() < .5f; float side = (chance() < .5f ? -1 : 1) * (away ? .5f + chance() : chance() * .15f); Vec d = b.entry - originOf(player); off = away ? Vec{ -d.y, d.x, 0 } * side : Vec{}; b.glance = t + (away ? .5f + chance() * .6f : 1.5f + chance() * 3); }
    b.look = b.entry + off + Vec{ 0, 0, 50 }; b.gaze = 1; b.on = false; return true;
}
bool botDock(void*, void*, Value* a, int, Value*) { dock(*(Vec*)a[0].v); return true; }
bool botStop(void*, void* player, Value*, int, Value*) { ORDER; b.going = false; b.path.clear(); return true; }
bool botLook(void*, void* player, Value* a, int, Value*) { ORDER; b.look = *(Vec*)a[0].v; b.gaze = 1; b.on = false; return true; }
bool botWatch(void*, void* player, Value* a, int, Value*) {
    ORDER; void* who = a[0].type == tObject ? entityOf(a[0].v) : nullptr; u32 handle = who ? at<u32>(who, 0x45C) : ~0u;
    if (handle != b.watched || !b.gaze) b.on = false, b.errorUntil = 0;
    b.watched = handle; b.height = *(float*)&a[1].v; b.shot = *(float*)&a[2].v; b.gaze = who ? 2 : 0; return true;
}
bool botFire(void*, void* player, Value* a, int, Value*) { ORDER; b.burst = *(float*)&a[0].v; b.pause = *(float*)&a[1].v; if (!b.burst && b.firing) b.trigger = min(b.trigger, now() + .08f + .17f * chance()); return true; }        // 0 = target is gone: release the trigger after a short delay
bool botLock(void*, void* player, Value* a, int, Value*) {                      // lock of the smart weapon on this target
    BOT; void *weapon = entityOf(a[0].v), *target = entityOf(a[1].v); if (!weapon || !target) return true;
    int smart = at<u16>(weapon, 0x45C), index = at<u16>(target, 0x45C); if (smart != b.smart) for (Bot::Lock& l : b.locks) l.until = 0;
    Bot::Lock* free = b.locks; for (Bot::Lock& l : b.locks) { if (l.target == index) { free = &l; break; } if (l.until < free->until) free = &l; }
    *free = { index, (1u << ((u64 (*)(void*, void*))(server + LOCK_POINTS))(target, weapon)) - 1, now() + .3f }; b.smart = smart; return true;
}
bool botHold(void*, void* player, Value* a, int, Value*) { ORDER; b.hold = (int)a[0].v; return true; }
bool botTap(void*, void* player, Value* a, int, Value*) { ORDER; b.tap |= (int)a[0].v; return true; }
bool botGoing(void*, void* player, Value*, int, Value* r) { BOT; return give(r, tBool, b.going && !b.lost); }
bool botAimed(void*, void* player, Value*, int, Value* r) { BOT; return give(r, tBool, b.on); }
bool botSkill(void*, void* player, Value*, int, Value* r) { BOT; give(r, tFloat, 0); *(float*)&r->v = b.skill; return true; }
bool botTrain(void*, void* player, Value* a, int, Value*) { BOT; b.skill = *(float*)&a[0].v; b.trained = true; return true; }

// Ping on the scoreboard
static void (*connection)(int, int*, int*);
static void ping(int index, int* ms, int* lost) {
    connection(index, ms, lost);
    if (all[index & 31].skill) *ms = 20 + index * 13 % 47 + rand() % 9;
}

static int wanted, made;
bool fillWithBots(void*, void*, Value* a, int, Value*) { wanted = (int)a[0].v; return true; }

void bots() {                                                                   // called every frame
    static bool ready; static float last;
    if (!ready) { std::string d = chosen("difficulty"); if (d == "easy") enemies = { .1f, .45f }; if (d == "hard") enemies = { .7f, 1 }; }
    if (!ready) { ready = true; jump(server + THINK, (void*)think); connection = (decltype(connection))hook(server + 0x51FB60, (void*)ping, 15); }
    if (now() < last) { made = 0; for (Bot& b : all) b = Bot(); }       // map changed
    last = now(); navigation(); void* me = person();
    side = me ? at<int>(me, TEAM) : 0;
    if (made >= wanted || last < 3) return;
    u8* edict = (u8*)call(get("engine.dll", "VEngineServer022"), 49, names[made % 15], false, -1, 1.f, -1, 0);
    if (!edict) return;
    void* player = call(at<void*>(edict, 0x30), 5);
    at<u32>(player, FLAGS) |= 0x100;                                            // marks a player without a client
    static struct { int level, generation; } people[15]; auto& he = people[made % 15]; if (!he.level) he = { 1 + rand() % 50, rand() % 10 };
    at<int>(player, LEVEL) = he.level; at<int>(player, XP) = xpOf(he.level); at<int>(player, GENERATION) = he.generation;
    call(((Factory)GetProcAddress((HMODULE)server, "CreateInterface"))("LocalServerGameClients004", nullptr), 3, edict);     // completes the connection
    note("bot %s: %p flags %x", names[made++ % 15], edict, at<u32>(player, FLAGS));
}
