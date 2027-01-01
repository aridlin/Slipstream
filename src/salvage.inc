// Combat state kept with a flight so replays and navigation branches stay deterministic.
struct Wreckage {
    vec3 pos{}, drift{};
    float age = 3.f;
    int kind = 0;
    float catchWindow = 0;
};
struct Missile {
    bool active = false;
    float age = 0;
    vec3 pos{};
    int target = -1, count = 0;
    std::array<vec3, 25> path{};
};
std::array<Wreckage, 12> parts{};
int nextPart = 0;
float scrapReach() const { return radius(1.5f) * (run.perk(bko::Magnet) ? 1.25f : 1.f) + .5f * run.rank(SalvageCable); }
Missile rocket{};
float blastFX = 0, rocketJumpWindow = 0;
static constexpr float blastRadius = 8.3f, fallWindow = .46f;
bool airburstQueued = false;
float airburstFX = 0, recoveryFX = 0, fallGrace = 0;
vec3 blastPoint{}, rocketHeading{}, grabPoint{}, lootPoint{}, tether{};
static constexpr float summonTime = .42f;
std::array<vec3, 3> arcs{};
int arcCount = 0;
float harpoonFX = 0, shotgunFX = 0, flakFX = 0;
static constexpr float harpoonTime = 1.65f, harpoonTail = .11f;
int harpoonTarget = -1;
bool harpoonRight = false, winchHeld = false;
vec3 harpoonTip() const {
    return harpoonTarget >= 0 && foes[harpoonTarget].hp > 0 ? foes[harpoonTarget].pos : harpoonPoint;
}
bool reelHarpoon(Enemy &e);
void releaseHarpoon() {
    harpoonPoint = harpoonTip();
    harpoonTarget = -1;
    harpoonFX = min(harpoonFX, harpoonTail);
}
vec3 flakPoint{};
static constexpr float flakRadius = 6.5f, flakCore = 2.5f, flakLifetime = .35f;
unsigned flakHits = 0;
int flakBonus = 0;
float altCool = 0, altShotFX = 0, arcFX = 0;
vec3 altTracer{}, harpoonPoint{};
float primaryDuration(int model) const {
    constexpr float cooldown[] = {0, .128f, 1.8f, .65f, .84f, .86f, .51f};
    return model >= Riveter && model <= Flak ? cooldown[model] / (run.has(Overclock) ? 1.4f : 1.f) : 0.f;
}
void primaryFire(int model, bool secondary, bool right);
void flakTick();
float summon = 0;
float rocketFX = 0, reloadFX = 0, lootFX = 0;
int lootAmount = 0;
bool clinging = false, tearing = false;
bool grabbable(const Enemy &e) const;
bool recoverable(const Wreckage &part) const;
void destroy(Enemy &e, bool inHand = false);
void collect(vec3 at, int amount);
void scavenge(Input i);
void missileTick(Input i);
void detonate(bool manual = false, Input input = {});
