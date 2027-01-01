#pragma once
#include "airbattle.hpp"
#include "room_view.hpp"
#include <sstream>
#include <string>

// Poses travel in formation space. A local time-slip, pause or slower
// rendering clock must not send the other pilot kilometres downrange.
namespace flightroom {
inline std::string pose(const Game &g) {
    auto p = g.floor < 0 ? g.p - wind * g.time : g.fleet[g.floor].pose.local(g.p);
    std::ostringstream wire;
    auto mm = [](float x) { return int(std::round(clamp(x, -50000.f, 50000.f) * 1000)); };
    // A resting slide advertises the supported co-op extension. Older
    // releases clamp negative values to zero. A -1 peer still gets exactly
    // the eight original crew fields, never the moving-support suffix.
    const int support = g.hasAirBattle() ? -3 : g.eventOwner() >= 0 ? -2 : -1;
    const int slide = g.linked && !g.slidePose ? support : mm(g.slidePose);
    // A paid Floormart reservation occupies the holster until pickup.
    // Even older partners must see that this slot cannot take a throw.
    const int second = !g.linked || g.run.second ? g.run.second : g.run.pendingGun;
    // A negative flash duration is clipped to zero by older S1 clients.
    // Negotiate crew seating without stealing the slide/section handshake.
    int flash = mm(g.shotFX);
    if (g.linked && (g.team.dual || flash == 0)) flash = -(g.team.calling ? 201 : 1) - clamp(flash, 0, 160);
    wire << g.floor << ',' << g.last << ',' << mm(p.x) << ',' << mm(p.y) << ',' << mm(p.z) << ','
         << mm(std::remainder(g.yaw, 6.2831853f)) << ',' << mm(g.pitch) << ',' << mm(g.speed) << ','
         << mm(g.gait) << ',' << mm(g.wingPose) << ',' << slide
         << ',' << g.run.gun << ',' << second << ',' << (g.run.second ? g.run.handsOut : g.run.handsOut & 1) << ',' << mm(g.elapsed) << ','
         << flash << ',';
    if (g.linked) {
        for (auto v : g.inflicted) wire << "0123456789ABCDEFGHIJKLMNOPQRSTUVW"[min(32, int(v))];
        // Old clients clamp the negative resting slide to zero. Send
        // extended controls only after seeing the other pilot opt in.
        const auto &a = g.team;
        if (a.capable) {
            int pilot = a.pilot == g.floor && !g.dead ? a.pilot : -1;
            vec3 helm = pilot < 0 ? vec3(0) : g.fleet[pilot].helm;
            wire << ':' << a.sent << ':' << a.kind << ':' << a.item << ':' << a.received << ':' << pilot
                 << ':' << mm(helm.x) << ':' << mm(helm.y) << ':' << mm(helm.z);
            if (a.sections && g.eventOwner() >= 0) {
                int key = 0;
                vec3 foot{};
                const bool battle = g.hasAirBattle();
                if (battle) {
                    for (float age : g.sorties)
                        wire << ':' << airbattle::ticks(age);
                } else
                    wire << ':' << g.eventTicks;
                if (g.section >= 0 && g.floor == g.eventOwner() && !g.dead &&
                    (battle ? airbattle::ferry(g.sections[g.section]) : g.eventTicks > 0)) {
                    const auto &s = g.sections[g.section];
                    // Each authored support at a station has a distinct
                    // lifetime, independent of pool allocation.
                    key = mm(s.stall);
                    foot = s.pose.local(g.p);
                }
                wire << ':' << key << ':' << mm(foot.x) << ':' << mm(foot.z);
            }
        }
        // No new relay fields. The optional suffix only reaches a pilot
        // who already advertised support. Position is the same pose above.
        if (a.dual && g.aboard() && !g.dead && !g.won) {
            const auto &s = a.seat;
            wire << '.' << s.role << ':' << s.id << ':' << s.side << ':' << mm(s.fuel) << ':'
                 << mm(s.v.x) << ':' << mm(s.v.y) << ':' << mm(s.v.z);
            // Count shots across polls so even a brief trigger tap is audible.
            if (s.role == Game::Team::Gunner) wire << ':' << a.shots;
        }
    } else wire << '-';
    return wire.str();
}

struct Wingman {
    Game model;
    bool seen = false;
    vec3 destination{}, current{};
    float seatAge = 0;
    float yaw = 0;
    int supportKey = 0;
    vec3 supportFoot{};
    bool receive(const std::string &word, Game &local) {
        if (word == "-") { seen = false; return false; }
        std::istringstream wire(word);
        int a[16];
        char comma;
        for (int &i : a)
            if (!(wire >> i >> comma) || comma != ',') return false;
        std::string damage;
        if (!(wire >> damage) || a[0] < -1 || a[0] >= int(local.fleet.size()) ||
            a[1] < 0 || a[1] >= int(local.fleet.size()) || a[11] < Riveter || a[11] > Flak ||
            a[12] < 0 || a[12] > Flak || a[13] < 0 || a[13] > 3) return false;
        auto at = vec3(a[2], a[3], a[4]) / 1000.f;
        if (glm::length(at) > (a[0] < 0 ? 5000.f : 90.f)) return false;
        int sent = 0, kind = 0, item = 0, ack = 0, pilot = -1;
        vec3 command{};
        bool extended = false;
        int ticks = 0, key = 0, footX = 0, footZ = 0;
        airbattle::Clocks clocks{};
        const bool battle = local.hasAirBattle();
        const bool dual = local.linked && ((a[15] >= -161 && a[15] <= -1) ||
                                            (a[15] >= -361 && a[15] <= -201));
        const bool help = dual && a[15] <= -201;
        if (dual) a[15] = -a[15] - (help ? 201 : 1);
        Game::Team::Seat seat{};
        int shots = 0;
        if (local.linked) {
            if (auto end = damage.find('.'); end != std::string::npos) {
                std::string fields = damage.substr(end + 1);
                damage.resize(end);
                std::replace(fields.begin(), fields.end(), ':', ' ');
                std::istringstream data(fields);
                int fuel, x, y, z;
                if (!dual || a[0] != -1 || !(data >> seat.role >> seat.id >> seat.side >> fuel >> x >> y >> z)
                    || (seat.role == Game::Team::Gunner && (!(data >> shots) || shots < 0 || shots > 144))
                    || !data.eof() || (seat.role != Game::Team::Pilot && seat.role != Game::Team::Gunner)
                    || seat.id < 0 || seat.id >= int(local.inflicted.size()) ||
                    (seat.side != -1 && seat.side != 1) || fuel < 0 || fuel > 8000 ||
                    x < -14001 || x > 14001 || y < -7001 || y > 10001 || z < -20001 || z > 2001)
                    return false;
                seat.fuel = .001f * fuel;
                seat.v = .001f * vec3(x, y, z);
            }
            if (auto pos = damage.find(':'); pos != std::string::npos) {
                std::string packed = damage.substr(pos + 1);
                damage.resize(pos);
                std::replace(packed.begin(), packed.end(), ':', ' ');
                std::istringstream extra(packed);
                int x, y, z;
                if (!(extra >> sent >> kind >> item >> ack >> pilot >> x >> y >> z) ||
                    sent < 0 || sent > 10000000 || ack < 0 || ack > local.team.sent || kind < 0 ||
                    kind > Game::Team::Gun || item < 0 || item > Flak ||
                    (kind == Game::Team::Gun && item <= Riveter) || pilot < -1 ||
                    (pilot >= 0 && (pilot != a[0] || !local.fleet[pilot].finned())) || x < -11000 ||
                    x > 11000 || y < -3000 || y > 4000 || z < -4000 || z > 4000)
                    return false;
                if (!extra.eof()) {
                    if (battle) {
                        for (auto &age : clocks)
                            if (!(extra >> age) || age < 0 || age > airbattle::finalTick)
                                return false;
                        ticks = clocks[airbattle::intercept];
                    } else if (!(extra >> ticks) || ticks < 0 || ticks > Game::eventLimit)
                        return false;
                    int width = battle ? 5801 : 3301;
                    if (!(extra >> key >> footX >> footZ) || !extra.eof() || local.eventOwner() < 0 ||
                        key < 0 || key > 9000 || (key && (!ticks || a[0] != local.eventOwner())) ||
                        footX < -width || footX > width || footZ < -3901 || footZ > 3901)
                        return false;
                }
                command = vec3(x, y, z) * .001f;
                extended = true;
            }
            if (damage.size() != local.allyHits.size() ||
                damage.find_first_not_of("0123456789ABCDEFGHIJKLMNOPQRSTUVW") != std::string::npos) return false;
            for (size_t j=0; j<damage.size(); ++j) {
                int n = damage[j] <= '9' ? damage[j] - '0' : damage[j] - 'A' + 10;
                local.allyHits[j] = max(int(local.allyHits[j]), n);
            }
        }
        if (local.linked) {
            local.team.sections |= a[10] == (battle ? -3 : -2) && local.eventOwner() >= 0;
            if (battle)
                airbattle::observe(local, clocks);
            else if (ticks)
                local.catchUpEvent(ticks);
        }
        supportKey = key;
        supportFoot = vec3(footX, 0, footZ) * .001f;
        auto &g = model;
        if (!seen) g = local;
        g.ride = g.mantle = -1;
        g.team = {};
        g.team.seat = seat;
        g.team.mount = .4f;
        g.rotorHeat = seat.role == Game::Team::Gunner ? 1.f : 0.f;
        g.spinning = g.onRail() && a[15] > 0;
        g.dead = g.won = g.shop = false;
        g.floor = a[0]; g.last = a[1];
        destination = at;
        seatAge = 0;
        yaw = clamp(a[5], -3142, 3142) * .001f;
        g.pitch = clamp(a[6], -1470, 1370) * .001f;
        g.speed = clamp(a[7], 0, 180000) * .001f;
        g.gait = clamp(a[8], -50000000, 50000000) * .001f;
        g.wingPose = sat(a[9] * .001f);
        g.gliding = g.wingPose > .5f;
        g.slidePose = sat(a[10] * .001f);
        g.run.gun = a[11]; g.run.second = a[12]; g.run.handsOut = a[13];
        g.syncHands();
        g.elapsed = clamp(a[14], 0, 50000000) * .001f;
        g.shotFX = clamp(a[15], 0, 160) * .001f;
        if (!seen) g.yaw = yaw;
        blend(local, 0);
        seen = true;
        if (local.linked) {
            auto &state = local.team;
            state.dual |= dual;
            state.help = help;
            state.other = seat;
            state.otherShots = shots;
            state.capable |= extended || a[10] == -1 || state.sections;
            state.remote = pilot;
            state.command = command;
            state.ack = max(state.ack, ack);
            // The relay can repeat snapshots during a retry. Consume each
            // committed throw/catch only once and echo its sequence.
            if (sent > state.received) {
                local.receiveGift();
                state.received = sent;
                float dist = glm::distance(g.p, local.p);
                if (kind == Game::Team::Gun || kind == Game::Team::Scrap) {
                    state.incoming = kind;
                    state.gift = item;
                    state.receiveFX = .45f;
                } else if (!local.dead && !local.won && !local.aboard() && local.ride < 0 && local.mantle < 0 &&
                           ((kind == Game::Team::Hook && dist <= 55) ||
                            (kind == Game::Team::Hand && local.floor < 0 && dist < (state.calling ? 15 : 11)))) {
                    if (local.floor >= 0)
                        local.floor = -1;
                    state.incoming = kind;
                    state.pull = state.receiveFX = kind == Game::Team::Hand ? .61f : 1.26f;
                    local.velocity.y = max(4.f, local.velocity.y);
                    local.dashLeft = local.slideTime = 0;
                }
            }
        }
        return true;
    }
    void blend(const Game &local, float dt) {
        auto &g = model;
        g.fleet = local.fleet;
        g.time = local.time;
        vec3 goal = g.floor < 0 ? destination : g.fleet[g.floor].pose.world(destination) - wind * local.time;
        // Between polls a seated pilot keeps moving in formation space.
        // Bound dead reckoning so a pause can't drag a gunner downrange.
        if (g.aboard()) {
            seatAge = min(.22f, seatAge + dt);
            goal += g.team.seat.v * seatAge;
        }
        float t = !seen || glm::distance(current, goal) > 10.f ? 1.f : 1 - expf(-dt * 16);
        current += (goal-current)*t;
        // A spectating pilot may have stopped simulating before the cargo
        // broke up. Carry the visible rider in the local moving frame. The
        // regular parent-relative pose remains the fallback for older peers.
        g.sections = local.sections;
        g.sorties = local.sorties;
        g.section = -1;
        if (supportKey && g.floor == local.eventOwner()) {
            for (int i = 0; i < int(g.sections.size()); ++i) {
                const auto &s = g.sections[i];
                if (s.owner == g.floor && s.landable() && int(std::round(s.stall * 1000)) == supportKey &&
                    s.contains(supportFoot, .002f)) {
                    g.section = i;
                    current = s.pose.world(supportFoot) - wind * local.time;
                    break;
                }
            }
        }
        g.p = current + wind * local.time;
        g.yaw += std::remainder(yaw - g.yaw, 6.2831853f)*t;
        g.airborne = g.floor < 0 ? 1.f : 0.f;
        g.velocity = mat3(Y(g.yaw)) * vec3(0,0,-g.speed);
        g.foes = local.foes;
    }
};

struct Frame {
    int seq, round, stage, ms, winner, down, ready, scores[2], revivals[2], spent[2], scrap;
    char phase;
    std::string pose;
    // Optional S1 tail. Legacy replies offer no proof a sent pose was rejected.
    int peerAgeMs = 0, accepted = -1, peerSuit = -1;
    bool parse(std::istream &in, int expected) {
        if (!(in >> seq >> round >> stage >> phase >> ms >> winner >> down >> ready >> scores[0] >>
              scores[1] >> revivals[0] >> revivals[1] >> spent[0] >> spent[1] >> scrap >> pose)) return false;
        peerAgeMs = 0;
        accepted = peerSuit = -1;
        if (in >> peerAgeMs) {
            if (!(in >> accepted) || peerAgeMs < 0 || peerAgeMs > 25000 || accepted < -1 || accepted > seq)
                return false;
            std::string extension;
            if (in >> extension && extension == "SUIT1") {
                if (!(in >> peerSuit) || peerSuit < 0 || peerSuit > 3) return false;
            }
        }
        return seq == expected && round >= 1 && stage >= 1 && stage <= stages &&
            std::string("WBGIEX").find(phase) != std::string::npos &&
            down >= 0 && down <= 3 && ready >= 0 && ready <= 3 && winner >= -1 && winner <= 1 &&
            scores[0] >= 0 && scores[1] >= 0 && scores[0] <= stages && scores[1] <= stages;
    }
};

struct Match {
    std::string token, packet;
    uint32_t seed = 0;
    int seq = 0, round = 0, paid = 0, received = 0, reserved = 0;
    char phase = 'W', sent = 0;
    bool ready = false, revive = false, reported = false, legacyJoin = false;
    float after = 0, outage = 0, peerAge = 0;
    int posted = 0, firstPost = 0, peerSuit = -1;
    static constexpr float stale = 1.5f;
    Run entry;
    Wingman peer;
    void start(Game &g, RoomView &v, const Frame &f) {
        if (v.sprint) {
            // Fixed, equal kits on stages 1, 3 and the crossing convoy.
            // Neither inventory nor a failed heat carries into a rematch.
            entry.begin(seed, {});
            entry.stage = f.stage;
            entry.setRewinds(0);
            v.fastCount = f.round > 1;
            if (f.stage == 1) v.outcomes[0] = v.outcomes[1] = v.outcomes[2] = -1;
        } else if (!round) {
            entry.begin(seed, {});
            entry.setRewinds(0);
            if (v.coop) entry.scrap = 5;
        } else if (f.stage > entry.stage) {
            entry = g.run;
            entry.stage = f.stage;
            entry.hearts = max(1, entry.hearts);
            entry.setRewinds(0);
        }
        // A wipe replays the original inventory, never a post-wipe wallet.
        round = f.round;
        paid = received = reserved = 0;
        posted = firstPost = 0;
        peerAge = 0;
        ready = revive = reported = v.ready = v.pending = v.peerDown = v.peerReady = false;
        peer = {};
        v.peerDeck = 0;
        v.message.clear();
        v.stage = f.stage;
        g.rules = {};
        entry.fixedLoadout = true;
        g.stage(entry, 1);
        g.linked = v.coop;
        g.racing = !v.coop;
        g.team.guest = v.seat == 1;
    }
    bool stop(Game &g, RoomView &v, const Frame &f) {
        if (v.sprint || f.winner < 0) return false;
        // A throw immediately removes cargo. A partner can finish before
        // the next upload reaches the relay. Return only a provably missing
        // throw. A lost reply or delayed peer acknowledgement isn't proof.
        auto &a = g.team;
        if (a.sent > a.ack && (posted < a.sent || (f.accepted >= 0 && f.accepted < firstPost))) {
            if (a.kind == Game::Team::Scrap)
                ++g.run.scrap;
            else if (a.kind == Game::Team::Gun) {
                g.run.unlock(a.item);
                g.syncHands();
            }
            a.ack = a.sent;
        }
        g.receiveGift();
        bool mine = f.winner == v.seat;
        // Don't award a gold time to someone still on the starting deck.
        float seconds = mine ? g.elapsed : max(g.elapsed, 2 * g.goal());
        if (!mine && v.coop && peer.seen && peer.model.elapsed > 0) seconds = peer.model.elapsed;
        auto &r = g.run;
        int order = r.pendingGun;
        r.deliver(seconds, g.goal(), g.perfects);
        r.hearts = max(1, r.hearts);
        if (!v.coop || !f.down) return true;
        // deliver() resolves pickup before restocking. Only an existing
        // order may be collected on a skipped Floormart visit.
        if (order && !r.pendingGun)
            v.message = std::string("FLOORMART   /   ") + gunName(order) + " COLLECTED";
        else v.message = r.floormart() ? "FLOORMART SKIPPED   /   NO ORDER DUE" :
                         r.stage % 2 ? "SHOP SKIPPED   /   PILOT DOWN" : "SUPPLIES SKIPPED   /   PILOT DOWN";
        return false;
    }
};
}
