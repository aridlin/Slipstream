// Combat state kept with a flight so replays and navigation branches stay deterministic.
struct Wreckage {
    vec3 pos{}, drift{};
    float age = 3.f;
    int kind = 0;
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
Missile rocket{};
float blastFX = 0, rocketJumpWindow = 0;
vec3 blastPoint{}, rocketHeading{}, grabPoint{}, lootPoint{}, tether{};
static constexpr float summonTime = .42f;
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
void detonate();
