#pragma once
#include <algorithm>
#include "difficulty.hpp"
#include "endless_plan.hpp"
#include "expedition.hpp"
#include <array>
#include <cmath>
#include <cstdint>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <vector>
// Select the long-standing x86-64 libm entry points so that binaries built
// with glibc 2.43 can still run on systems with the 2.38 runtime.
#if defined(__GLIBC__) && defined(__x86_64__) && !defined(__ILP32__)
asm(".symver atan2f,atan2f@GLIBC_2.2.5");
asm(".symver sqrtf,sqrtf@GLIBC_2.2.5");
#endif
using glm::mat3;
using glm::mat4;
using glm::vec2;
using glm::vec3;
using std::abs;
using std::clamp;
using std::max;
using std::min;
inline mat4 T(vec3 p) {
    return glm::translate(mat4(1), p);
}
inline mat4 X(float a) {
    return glm::rotate(mat4(1), a, vec3(1, 0, 0));
}
inline mat4 Y(float a) {
    return glm::rotate(mat4(1), a, vec3(0, 1, 0));
}
inline mat4 Z(float a) {
    return glm::rotate(mat4(1), a, vec3(0, 0, 1));
}
inline float sat(float x) {
    return clamp(x, 0.f, 1.f);
}
inline float ease(float x) {
    x = sat(x);
    return x * x * (3 - 2 * x);
}
inline float moveTo(float v, float target, float step) {
    return v + clamp(target - v, -step, step);
}
constexpr float cruise = 69.f, timestep = 1.f / 144;
constexpr vec3 wind{0, 0, -cruise};
struct Pose {
    vec3 p{}, v{};
    mat3 rot{1};
    float yaw = 0, pitch = 0, roll = 0, flap = 0, turn = 0, throttle = 0;
    mat4 model() const { return T(p) * mat4(rot); }
    vec3 world(vec3 l) const { return p + rot * l; }
    vec3 local(vec3 w) const { return glm::transpose(rot) * (w - p); }
};
struct Craft {
    int style = 0, climb = 0;
    static constexpr float rungY(int i) { return i ? -1.42f * i : .025f; }
    static constexpr float bottom(int n) { return n < 2 ? -2.02f : n == 2 ? -3.48f : -4.92f; }
    float wreck = -1;
    // breakaway is reserved for an authored, optional route.
    bool breakaway = false;
    int tear = 0;
    // Signed side of a primed mounting, then the side missing after release.
    int mounting = 0, sheared = 0;
    static constexpr float failureTime = 1.24f;
    float boltTime = 0;
    vec3 bolt(int side) const { return pose.world({5.28f * side, -.74f, -.75f}); }
    vec3 hub(int side) const { return pose.world({5.28f * side, -2.89f, -.44f}); }
    static constexpr int cutLeft = 10, cutRight = 11;
    float stress = 0, stressRate = 0;
    bool weak() const { return compact() || style == 3; }
    bool heli() const { return style < 0; }
    bool compact() const { return heli() || style == 4 || style == 6; }
    bool finned() const { return style >= 0 && style <= 2; }
    int hull() const {
        if (sheared)
            return sheared < 0 ? cutLeft : cutRight;
        return climb ? 6 + climb : heli() ? 1 : std::max(0, style < 3 ? 0 : style);
    }
    vec3 base{}, helm{};
    int supply = 0;
    float orbit = 0;
    float side = 0, heave = 0, surge = 0, phase = 0, freq = 1;
    Pose pose, old;
    Pose at(float t) const;
    mat4 chopper(float t) const;
    void update(float t) {
        old = pose;
        pose = at(t);
    }
};
// The top of each detached section is its local XZ plane. Its owner
// remains the route station even when its motion departs from the hull.
struct Section {
    enum Kind { Wing, Cargo, Courier };
    Kind kind = Cargo;
    int owner = -1, side = 0;
    Pose pose, old;
    vec3 half{}, spin{};
    vec3 glide{}; // Target airspeed of a deliberately released wing.
    float age = 0, stall = 0;
    bool live() const { return owner >= 0; }
    bool landable() const { return live() && age < stall; }
    bool contains(vec3 foot, float extra = 0) const {
        return abs(foot.x) <= half.x + extra && abs(foot.z) <= half.z + extra &&
               (kind != Courier || abs(foot.x) + abs(foot.z) <= 6.86f + extra);
    }
    void advance();
};

struct Input {
    float x = 0, f = 0;
    bool jump = false, hold = false, dash = false, dive = false;
    bool fire = false, pulse = false, board = false;
    bool grab = false, rocket = false, altFire = false;
    bool leftPress = false, rightPress = false;
    bool ignite = false;  // Time Slip held at the EMP press, not another trigger
};
enum Event {
    Foot = 1,
    Touch = 2,
    Burst = 4,
    Catch = 8,
    Bump = 16,
    Leap = 32,
    Spring = 64,
    Boost = 128,
    Perfect = 256,
    Purchase = 512,
    Kill = 1024,
    Fire = 2048,
    Blast = 4096,
    Pulse = 8192,
    Impact = 16384,
    Board = 32768,
    Saved = 65536,
    Volley = 131072,
    Snap = 262144,
    Contact = 524288,
    Detonation = 1048576,
    Slide = 2097152,
    Flyby = 4194304,
    Katana = 8388608,
    Stress = 16777216,
    Couple = 33554432,
    Uncouple = 67108864,
    NearMiss = 134217728
};
enum Threat { Hornet, Kite, Dart, Splitter, Gunship, Harrier, Winch, Scythe, Relay, Mortar, Cathedral };
struct Enemy {
    // A Harrier reserves a second lane. A Mortar sends a low annular
    // front through the impact point. Keep both clocks on the rewind tape.
    enum Pattern { Ordinary, Bracket, FollowUp, Fuse, Pressure, Pursuer };
    Pattern pattern = Ordinary;
    float waveAge = 0, waveGap = 0;
    static constexpr float shellRadius = 3.65f, waveDelay = .36f, waveEnd = 1.15f;
    static constexpr float waveTop = .48f, waveBottom = -.84f, waveWidth = .46f;
    float radiusAt(float phase) const {
        return shellRadius + 8.6f * sat((phase - waveDelay) / (waveEnd - waveDelay));
    }
    int encounter = -1;
    int kind = 0, hp = 0, deck = -1;
    float age = 0, duration = 3, bank = 0, yaw = 0, hit = 0, side = 1, pitch = 0;
    vec3 pos{}, aim{}, start{}, entry{};
    float volley = 0, muzzle = 0, stagger = 0;
    vec3 shot{};
    float flybyLift = 0, arrival = 0, arrivalLength = 0, flyTime = 0;
    vec3 fighter{}, source{};
    bool locked = false, boarded = false, stolen = false, secondPass = false;
    int pilot = 3;
    int hullFraction = 0, pilotFraction = 0;
    float fall = 0, pistol = 0, detachTime = 0, approachLock = 0;
    bool mounted() const { return kind == Dart && arrival > .33f; }
    int plating() const {
        return kind == Cathedral ? 32 : kind == Relay ? 5 : kind == Mortar ? 7 : kind == Harrier ? 4 : kind == Winch ? 6 : kind == Scythe ? 3 : kind == Gunship ? 16 : kind == Kite ? 8 : kind == Dart ? 5 : kind == Splitter ? 5 : 2;
    }
    bool mountable() const { return kind == Kite || kind == Dart; }
    float remaining() const { return duration - age; }
    vec3 shellAt(float u) const {
        return glm::mix(shot, aim, u) + vec3(0, 17 * u * (1 - u), 0);
    }
    const char *name() const { return nameOf(kind); }
    static const char *nameOf(int kind) {
        return kind == Cathedral ? "CATHEDRAL" : kind == Mortar ? "MORTAR" : kind == Relay ? "RELAY" :
               kind == Harrier ? "HARRIER" : kind == Winch ? "WINCH" : kind == Scythe ? "SCYTHE" :
               kind == Gunship    ? "GUNSHIP"
               : kind == Kite     ? "KITE"
               : kind == Dart     ? "MISSILE"
               : kind == Splitter ? "BROOD"
                                  : "FPV";
    }
};
// Damage immunity is also granted on a safe recovery. This cue is created
// only by an accepted hit and survives removal of the attacker.
struct HurtCue {
    static constexpr float duration = .98f;
    float remaining = 0;
    vec3 direction{};
    int source = -1, lost = 0;
    bool armor = false;
    float age() const { return duration - remaining; }
    float flinch() const {
        float t = age();
        float kick = ease(t / .042f) * (1 - ease((t - .042f) / .16f));
        float settle = ease((t - .13f) / .09f) * (1 - ease((t - .22f) / .16f));
        return (kick - .17f * settle) * (armor ? .56f : lost == 2 ? 1.3f : 1.f);
    }
};
struct Debris {
    vec3 p{};
    float age = 2;
    float scale = 0;
};
enum class Weather { Clear, Storm, Night, Valley, Front, Sunrise, Blackout };
struct Game {
    // Only the discarded runner can be copied into an echo. Inventory,
    // input, projectiles, scores and the current echo never enter its tape.
    struct Echo {
        static constexpr float height = 1.65f, radius = 1.55f;
        static constexpr float pulseLife = .47f, pulseTail = .18f;
        bool active = false, fired = false, stepped = false, pulsed = false;
        int floor = -1;
        vec3 p{}, velocity{}, aim{0,0,-1}, end{};
        float yaw = 0, pitch = 0, wingPose = 0, gait = 0, speed = 0;
        float age = 0, remaining = 0, flash = 0, stepFX = 0;
    } echo;
    bool echoUsed = false;
    float echoRange = 0;
    bool echoAllowed() const {
        return !rules.peaceful && !convoy.active && !linked && !racing && !shop && !won;
    }
    bool echoTarget() const {
        if (!echo.active || echo.age < .12f) return false;
        float gap = glm::distance(p, echo.p);
        return gap > 3.f && gap < 34.f;
    }
    bool canPulseEcho() const {
        if (!echoAllowed() || dead || run.fixedLoadout || run.stage <= interval || !echo.active || echo.stepped ||
            echo.age < .12f || echo.remaining < Echo::pulseTail || pulseCD > timestep || clinging ||
            ride >= 0 || mantle >= 0)
            return false;
        const float gap = glm::distance(p, echo.p);
        return gap >= 6.f && gap <= 42.f;
    }
    void pulseEcho();
    void echoTick(vec3 from, Input i);
    Weather weather = Weather::Clear;
    struct Convoy {
        bool active = false;
        int day = 0, generated = 0, passed = 0, pickups = 0, metres = 0, tier = 0;
        float offset = 0, supplyFX = 0;
        int gift = 0, personal = 0, world = -1;
        bool ranked = false, writeFailed = false;
        bool custom = false;
        EndlessPlan plan{};
        bool infinite() const { return custom && plan.unlimited(); }
        Weather skyAt(int decks) const;
    } convoy;
    void endless(int day, int route, FlightRules choice, const EndlessPlan *setup = nullptr);
    void extendConvoy();
    void convoyTick();
    void shiftOrigin();
    float progressZ() const { return convoy.offset - p.z - cruise * time; }
    float weatherClock() const { return time + (convoy.active ? fleet.front().orbit : 0.f); }
    float originZ() const { return convoy.active ? cruise * fleet.front().orbit + convoy.offset : 0.f; }
    float battlefield() const {
        if (convoy.active)
            return -50.f;
        float y = 0.f;
        for (auto &deck : fleet)
            y = min(y, deck.base.y);
        return y - 43.f;
    }
    enum Current { Still, Wake, Wash, Exhaust, Draft, Thermal };
    Current current = Still;
    float currentFX = 0, heat = 0, washLock = 0, draft = 0;
    bool rigActive(int id) const {
        return (convoy.active ? convoy.custom : run.stage > interval) && !linked && !racing &&
               !rules.peaceful && run.has(id);
    }
    int coilDeck = -1, coilTicks = 0;
    float flakClock = 3.2f, shellLeft = 0;
    vec3 battery{}, impact{};
    bool racing = false, peerLive = false;
    vec3 peerPos{}, peerDir{};
    float peerSpeed = 0;
    int peerFloor = -1;
    struct Team {
        // Pilot and gunner stations use a separate short-lived vehicle.
        enum Role { Free, Pilot, Gunner };
        static constexpr float fuelTime = 8.f;
        struct Seat {
            int role = Free, id = -1, side = 1;
            float fuel = 0;
            vec3 v{};
            float bank() const { return -.012f * v.x; }
            mat3 rotation() const { return mat3(X(.005f * v.z) * Z(bank())); }
            vec3 rail() const { return rotation() * vec3(-2.24f * side, 0, 1.15f); }
        } seat, other;
        bool dual = false, calling = false, help = false, bridge = false;
        float mount = 0, struck = 0;
        int shots = 0, otherShots = 0, launched = 0;
        int drill = Free;
        bool released = false, evaded = false;
        enum Action { None, Hand, Hook, Scrap, Gun };
        int sent = 0, received = 0, ack = 0, kind = None, item = 0;
        int incoming = None, gift = 0, pilot = -1, remote = -1;
        bool capable = false, guest = false, sections = false;
        vec3 command{};
        float sendFX = 0, receiveFX = 0, pull = 0, gripCD = 0;
        bool busy() const { return sent > ack || sendFX > 0; }
    } team;
    int giftGun() const {
        return run.gun > Riveter && !rightOnly() ? run.gun : run.second > Riveter ? run.second : 0;
    }
    bool aboard() const { return team.seat.role != Team::Free; }
    bool flyingLift() const { return team.seat.role == Team::Pilot; }
    bool onRail() const { return team.seat.role == Team::Gunner && team.mount >= .4f; }
    void drillTick();
    void launchCover();
    void coverTick(Enemy &);
    bool captureReady() const;
    bool canJoinLift() const;
    bool catchReady() const;
    void takeControls(Enemy &e);
    void leaveLift();
    void liftTick(Input i);
    bool pilotSeat() const;
    bool aimingAlly(float radius) const;
    bool teamSend(int action);
    void teamInput(Input &i);
    void teamTick();
    void receiveGift();
    void crewMotion();
    void raceDraft();
    static Weather forecast(int leg);
    static constexpr float stormPeriod = 6.87f;
    float stormClock() const { return weatherClock() + (seed % 31) * .1f; }
    float boltSide() const { return sinf(31 * floorf(stormClock() / stormPeriod) + .83f); }
    vec2 stormBand() const;
    float stormStrength() const;
    float gustAt(float seconds) const;
    float gust() const { return gustAt(weatherClock()); }
    float lightning() const;
    bool relayHold = false;
    static constexpr float relayPeriod = 6.8f;
    float relayClock(float back = 0) const { return (time - back) + 3.85f + float((seed >> 3) % 17) * .082f; }
    float relayAge() const { return fmodf(relayClock(), relayPeriod); }
    int relayCycle() const { return int(relayClock() / relayPeriod); }
    bool relayStrike() const { return int(relayClock(timestep) / relayPeriod) != relayCycle(); }
    float relaySide() const { return (relayCycle() ^ seed) & 1 ? -1.f : 1.f; }
    bool relayReady() const {
        return weather == Weather::Blackout &&
               relayAge() < (rules.peaceful || run.quietFlight ? 3.55f : aggressive() ? 1.86f : 2.64f);
    }
    bool relayWing(int id) const {
        return weather == Weather::Blackout && id >= 0 && id + 3 < int(fleet.size()) &&
               fleet[id].style == 3 && fleet[id].wreck < 0 && fleet[id+3].wreck < 0 &&
               fleet[id+1].base.z == fleet[id+2].base.z;
    }
    void relayJump(int launch, vec3 intent);
    void airflow();
    // Discarded with the current flight, including on a rewind to launch.
    struct Updraft {
        bool climbing = false, crest = false;
        static constexpr float height = 12.5f;
    } updraft;
    bool hasUpdraft() const;
    vec3 updraftAt(float rise) const;
    bool rideUpdraft(const Input &i);
    void hazards();
    float terrain(float x, float z) const;
    vec2 corridor(float z) const;

#include "salvage.inc"
#include "style.inc"
    std::vector<Craft> fleet;
    bool pulling = false, atBox = false;
    float gripAge = 0, releaseGrace = 0, repairGrace = 0;
    bool panelLatch = false;
    int hands = 0;
    vec3 anchor{};
    int boxCraft = -1;
    vec3 boxBase{};
    void placeBox();
    vec3 panel() const;
    struct Hold {
        int craft = -1, rung = 0;
        vec3 edge{}, top{};
        bool ready = false;
    };
    float holdRadius() const { return (run.has(LongReach) ? 2.85f : 2.16f) * (weapon ? 1.f : 1.48f); }
    Hold findHold(int id, vec3 at, vec3 travel, bool anticipate = false) const;
    Hold nextHold() const;
    int rung = 0, stepHand = 0, lastButtons = 0, stepQueue = 0, climbed = 0;
    float shiftTime = 0;
    bool stepUp = false;
    vec3 lastLip{};
    static constexpr float handTime = .19f;
    void resetClimb();
    void climbTick(Input);
    bool nearBox() const;
    void detach();
    void edgeTick(Input);
    uint32_t seed = 0;
    int difficulty = 1;
    FlightRules rules{};
    int weapon = 0;
    static constexpr float katanaTime = .46f;
    float katanaFX = 0;
    float shotFX = 0, pulseFX = 0;
    bool shop = false;
    float shopTime = 0;
    Run run;
    std::array<Enemy, 8> foes{};
    // Each seeded encounter has a stable slot even if an earlier wave got
    // skipped or the eight live enemy slots were recycled. Damage only grows
    // within a round, so merging repeated network snapshots is idempotent.
    using WingDamage = std::array<unsigned char, 96>;
    WingDamage inflicted{}, allyHits{};
    bool linked = false;
    void harm(Enemy &e, int points) {
        if (linked && e.encounter >= 0)
            inflicted[e.encounter] = min(32, inflicted[e.encounter] + points);
        e.hp -= points;
    }
    void mergeHits();
    void rescue();
    std::array<Debris, 10> sparks{};
    static constexpr int scrapSeconds = 4;
    int scrapTicks = 0;
    int shard = 0, wave = 0, trigger = 0, ride = -1, rideGoal = 0;
    float pulseCD = 0, cool = 0, damage = 0, hitFX = 0, rescueFX = 0, rideTime = 0, rideLength = 1,
          rideBuffer = 0;
    bool kicked = false;
    vec3 tracer{}, mountPoint{};
    void stage(Run campaign, int mode);
    void step(Input i);
    void combat(Input i);
    void explode(vec3 at, float scale);
    Enemy *spawn(int type, float side, float seconds, bool incoming = false);
    // Round the cumulative count to the nearest whole contact. This
    // accumulator travels with snapshots and resets for each leg.
    int enemyFraction = 50;
    int waveSize(int planned) {
        int scaled = planned * rules.enemiesPct + enemyFraction;
        enemyFraction = scaled % 100;
        return scaled / 100;
    }
    void rideOn(int index);
    vec3 rideContact(vec3 goal) const;
    void rideTick(Input i);
    static constexpr float panelLatchPoint = .55f;
    float panelProgress = 0, moduleFX = 0, panelPose = 0;
    bool onMissile() const { return ride >= 0 && foes[ride].kind == Dart; }
    float panelFocus() const { return onMissile() ? ease(panelPose) : 0.f; }
    bool panelOpen() const { return onMissile() && panelProgress >= panelLatchPoint; }
    vec3 missilePanel() const;
    void extractModule(Input i);
    void strike(Enemy &e);
    HurtCue hitCue;
    vec3 closestPass{};
    void bulletPast(vec3 point, vec3 centre) {
        const float gap = glm::distance(point, centre);
        if (gap > 2.85f || ride >= 0 || ((flags & NearMiss) && gap >= glm::distance(closestPass, centre)))
            return;
        closestPass = point;
        flags |= NearMiss;
    }
    void hitRunner(const Enemy &attacker);
    void gunshipTick(Enemy &e);
    void specialistTick(Enemy &e);
    bool primaryHit(Enemy &e, int amount, bool gun = true);
    bool canClimb() const { return !run.leftGun() || !run.rightGun(); }
    bool rightOnly() const { return run.rightGun() && !run.leftGun(); }
    bool leftSnag = false;
    bool leftReach() const { return rightOnly() || (!weapon && leftSnag && (clinging || lootFX > 0)); }
    // Resolve physical hand controls once, after any draw/stow on this tick.
    // The simulation, replays and touch buttons use action-based input.
    void handInput(Input &i, bool left, bool right) const {
        if (rightOnly()) {
            i.fire |= right;
            i.grab |= left;
        } else {
            // With both hands empty, fire is also the left grip (grabHands).
            i.fire |= left;
            if (run.rightGun())
                i.altFire |= right;
            else
                i.grab |= right;
        }
    }
    // A second click can lift a one-handed climber. A held button
    // stays latched and never vaults by itself.
    bool gripPressed(const Input &i) const {
        return weapon && canClimb() && !atBox && (rightOnly() ? i.leftPress : i.rightPress);
    }
    int grabHands(const Input &i) const {
        if(!canClimb()) return 0;
        return (i.grab ? (run.rightGun() ? 1 : 2) : 0) | (i.fire && !weapon ? 1 : 0);
    }
    void syncHands(){ weapon=run.leftGun()?run.leftGun():run.rightGun(); }
    bool toggleHand(int bit) {
        if (rules.peaceful) return false;
        if ((bit==2 && !run.second) || (bit==1 && run.stage<3 && run.gun==Riveter) ||
            mantle>=0 || ride>=0 || aboard() || summon>0 || spinning) return false;
        run.handsOut ^= bit;
        syncHands();
        return true;
    }
    bool bossShielded() const {
        for (auto &e : foes)
            if (e.hp > 0 && e.kind == Relay && e.boarded)
                return true;
        return false;
    }
    // Advance the hostile attack pattern in its own time. World drift,
    // entry animations and hit cues stay on the normal simulation clock.
    bool aggressive() const {
        return rules.mode() == FlightRules::Expert ||
               (difficulty == 2 && rules.enemiesPct >= 100 && rules.attackPct <= 100);
    }
    // Route difficulty alone never opts a Standard player into these attacks.
    bool advancedAttacks() const {
        return !rules.peaceful && !linked && !racing && !convoy.active && !shop && run.stage < stages &&
               rules.attackPct <= 80 && rules.enemiesPct >= 150;
    }
    // Predict once, then commit. Players can juke, brake or dash after lock.
    vec3 lead(float seconds) const {
        vec3 track(velocity.x + carry.x, 0, velocity.z + carry.z);
        return track * min(1.f, 22.f / max(1.f, glm::length(track))) * (seconds * rules.attackPct / 100.f);
    }
    float attackStep() const { return timestep / (rules.attackPct / 100.f); }
    void heavyTick(Enemy &);
    void deployBoss();
    struct Breach {
        vec2 at{0,-4.6f}, v{}, camera{};
        float initialYaw=0, exitHeight=0, escape=0, cut=0;
        bool armed=false, holdJump=false, pressed=false;
    } breach;
    Enemy wreckBoss{};
    bool onCore() const { return ride>=0 && foes[ride].kind==Cathedral; }
    int hookTarget() const;
    void grappleCore(int index);
    void coreTick(Enemy&,Input);
    bool flagship = false, bossDown = false;
    float finaleFX = 0;
    int bossPhase = 0;
    bool lockout() const { return !rules.peaceful && run.stage == stages && !bossDown; }
    bool inCabin() const { return ride >= 0 && foes[ride].kind == Gunship; }
    void cabinTick(Enemy &, Input);
    void crashTick(Enemy &);
    void rotaryTick(Input);
    bool spinning = false;
    float spin = 0, rotorHeat = 0, rocketCarry = 0, unhook = 0;
    int rotaryClock = 0;
    void missileApproach(Enemy &e);
    void approach(Enemy &e);
    void arrivalTick(Enemy &e);
    void flybyTick(Enemy &e);
    void poseTick(bool holdReady);
    void wreckCraft(int id);
    std::array<float, 5> sorties{}; // Flight 25, one clock per crossing.
    std::array<Section, 12> sections{};
    int section = -1;
    bool crossingStarted = false;
    // One authored moving event per round. Never send pool indices, which
    // differ when another aircraft has already broken up on one client.
    static constexpr int eventLimit = 15 * 144;
    int eventTicks = 0;
    bool hasAirBattle() const {
        return run.stage == 25 && !convoy.active && !rules.peaceful && rules.enemiesPct > 0 && fleet.size() >= 16;
    }
    int eventOwner() const {
        if (convoy.active || fleet.size() < 7)
            return -1;
        if (run.stage == 5 && fleet[3].climb)
            return 3;
        return (run.stage == 10 && fleet[5].breakaway) || hasAirBattle() ? 5 : -1;
    }
    void catchUpEvent(int ticks);
    struct Reel {
        vec3 offset{};
        float u = 0, age = 0, rest = 0, releasedAt = 0;
        bool latched = false, releaseJump = false;
    } reel;
    bool hasTanker() const { return !convoy.active && run.stage == 15 && fleet.size() > 7; }
    float tankerSide() const;
    vec3 tankerOrigin() const;
    vec3 hose(float u) const;
    bool refuelTick(const Input &i);
    bool stressCraft(int id, int side = 0, float warning = 1.35f);
    bool canRelease(int id) const;
    void releaseWing(int id);
    void shed(int id);
    void advanceSections();
    void sectionContact(vec3 from, int oldSection);
    vec3 deckMotion(int id, vec3 point, bool previous) const;
    float pulseRange() const { return (22.f + run.rank(PulseLens)) * (run.kit == Run::BroadPulse ? 2.f : 1.f); }
    float yb = 1.f;
    bool slowed = false, echoReady = false;
    float timeSlipDuration() const {
        return (run.kit == Run::Cryostat ? 4.f : 2.f) * (rules.timeSlipPct / 100.f) + .2f * run.rank(TimeCell);
    }
    float timeStep(float dt, bool held) {
        slowed = held && yb > 0 && !aboard() && floor < 0 && mantle < 0 && ride < 0 && !dead && !won;
        if (!slowed)
            return dt;
        const float duration = timeSlipDuration();
        float active = min(dt, duration * yb);
        yb = max(0.f, yb - active / duration);
        return dt - .65f * active;
    }
    float wingPose = 0;
    float slideTime = 0, slidePose = 0, slideCooldown = 0;
    bool slideLatch = false;
    bool sliding() const { return floor >= 0 && slideTime > 0; }
    float eyeHeight() const { return 1.59f - .68f * slidePose; }
    float airborne = 0, lean = 0, weight = 0, weightSpeed = 0, rush = 0, readyHand = 0, tuck = 0;
    float recoil() const {
        float age = .16f - shotFX;
        return ease(age / .019f) * (1 - ease((age - .019f) / .101f));
    }
    bool inReach(const Enemy &e) const;
    bool canWreck(const Enemy &e, int i) const {
        return i >= 0 && fleet[i].style != 5 && (fleet[i].weak() || e.kind == Dart);
    }
    vec3 sight() const { return mat3(Y(yaw) * X(pitch)) * vec3(0, 0, -1); }
    float radius(float extraReach = 0) const {
        return rules.reach((run.has(LongReach) ? 8.f : 4.f) * (weapon ? 1.f : 1.48f) + extraReach);
    }
    float time = 0, elapsed = 0, dist = 0;
    vec3 p{}, velocity{}, carry{};
    int floor = 0, last = 0, mantle = -1, chain = 0, flags = 0, attempt = 1, grabs = 0, dashes = 0;
    float yaw = 0, pitch = -.235f, hang = 0, buffer = 0, slam = 0, grip = 0, dashLeft = 0, dashFX = 0;
    float landingAge = 8, stride = 0, speed = 0, bounce = 0, roll = 0, grace = 0, stop = 0;
    float gripDuration = .2f, gait = 0, vaultFX = 0, padFX = 0, perfectFX = 0;
    float flow = 0, landingFX = 0, takeoffFX = 0;
    bool extra = false, boostUsed = false;
    int perfects = 0, springs = 0, reserves = 0;
    float goal() const { return dist / (16.9f - .56f * difficulty); }
    const char *grade() const {
        return elapsed <= goal()           ? "GOLD"
               : elapsed <= goal() * 1.21f ? "SILVER"
               : elapsed <= goal() * 1.50f ? "BRONZE"
                                           : "FINISHED";
    }
    vec3 hook{}, haul{}, lip{}, inertia{};
    bool started = false, gliding = false, diving = false, charged = true, won = false, dead = false;
    void generate(uint32_t s, int mode);
    void retry();
    void tick(Input i);
    void moveRunner(Input i);
    float localDeckY() const;
    void checkFall();
    void contacts(vec3 from, Input i = {}, const Hold *shown = nullptr);
    void attach(int id, vec3 a, vec3 b, vec3 edge);
    void land(int id, float y);
    vec3 target(int id, float ahead = 0) const;
};
// Keep a full wingspan between background traffic and the outermost
// deck, even on routes that bend away from the world origin.
inline float trafficLane(const Game &g, const Game *partner, float side) {
    float edge = max(0.f, side * g.p.x);
    if (partner) edge = max(edge, side * partner->p.x);
    for (const auto &deck : g.fleet)
        edge = max(edge, side * deck.base.x + abs(deck.side));
    return side * (edge + 43.f);
}
struct Slab {
    float lo = 0, hi = 0;
    bool walk = true;
};
struct Column {
    Slab parts[6];
    int n = 0;
    void add(float lo, float hi, bool walk = true) { parts[n++] = {lo, hi, walk}; }
};
Column profile(int kind, float x, float z);
float roof(int kind, float x, float z);
