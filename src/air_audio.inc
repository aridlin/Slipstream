// Included in aircraft_audio after Engine. All sources are 32 kHz field recordings.
// Measure closure before the camera rotates the stereo image. A closer but
// stationary engine should be louder, not forever accelerating in pitch.
struct Flypast {
    float lastTime = -1, lastRange = 0, ratio = 1;
    int source = -1;

    float follow(float time, float range, int id) {
        float dt = time - lastTime;
        if (time == lastTime && source == id)
            return ratio;
        // A rewind, a reused slot or a jump in the simulation clock is not
        // physical motion. Resume at neutral pitch and let Engine slew to it.
        ratio = 1;
        if (source == id && dt > .0001f && dt < .25f && abs(range - lastRange) < dt * 245.f)
            ratio = clamp(343.f / (343.f + (range - lastRange) / dt), .79f, 1.27f);
        lastTime = time;
        lastRange = range;
        source = id;
        return ratio;
    }
};

struct AirAudio {
    // Pool nacelles by propulsion type. Levels are bounded even at a fork.
    // Energy weighting moves the acoustic centre across banks and transfers
    // without snapping the pan when two planes exchange distance order.
    struct Group {
        float energy = 0, pan = 0, rear = 0, radial = 0, power = 0, level = 0;
        void add(vec3 delta, vec3 relative, vec3 right, vec3 forward, float throttle, float presenceScale = 1.f) {
            float range = glm::length(delta);
            float gain = presenceScale * ease((46.f - range) / 42.f);
            if (!gain)
                return;
            vec3 dir = delta / max(2.f, range);
            float weight = gain * gain;
            energy += weight;
            pan += weight * glm::dot(right, dir);
            rear += weight * sat(-glm::dot(forward, dir));
            radial += weight * glm::dot(relative, dir);
            power += weight * throttle;
            level = max(level, gain);
        }
        float side() const { return energy ? .7f * pan / energy : 0; }
        float load() const { return energy ? power / energy : 0; }
        float presence() const { return energy ? level * (1 - .36f * rear / energy) : 0; }
        float pitch() const {
            float speed = energy ? clamp(radial / energy, -52.f, 65.f) : 0.f;
            return 343.f / (343.f + speed);
        }
    };
    Engine buffeting, cloth, slap, roar, vanes, turbine;
    Engine couriers[3];
    Engine liftRotor, liftPower;
    float jetPan = 0, jetPanGoal = 0, rotorPan = 0, rotorPanGoal = 0;
    float jetRate = 1, jetRateGoal = 1, rotorRate = 1, rotorRateGoal = 1;
    float jetMix = 1, jetMixGoal = 1, rotorMix = 1, rotorMixGoal = 1;
    float shield = 1, shieldGoal = 1, bias = 0, biasGoal = 0;

    void track(const Game &g) {
        if (g.fleet.empty()) {
            *this = {};
            return;
        }
        vec3 right(cosf(g.yaw), 0, -sinf(g.yaw)), forward(right.z, 0, -right.x);
        vec3 ear = g.p + vec3(0, g.eyeHeight(), 0), motion = g.carry + g.velocity;
        // Keep the crossing rotors separate. A single shared emitter would
        // collapse the train to centre just as one overtakes the other.
        int n = 0;
        if (g.crossingStarted) {
            for (const Section &s : g.sections) {
                if (!s.live() || s.kind != Section::Courier)
                    continue;
                Group pass;
                pass.add(s.pose.world({0, -.86f, 0}) - ear, s.pose.v - wind - motion, right, forward,
                         s.pose.throttle);
                float rate = (1.33f + .38f * pass.load()) * pass.pitch();
                couriers[n].play(a_blade, .29f * pass.presence(), pass.side(), rate, n + 4);
                if (++n == 3)
                    break;
            }
        }
        for (; n < 3; ++n)
            couriers[n].target = 0;
        Group jets, rotors, fans;
        for (const auto &d : g.fleet) {
            if (d.wreck >= 0 || abs(d.pose.p.z - ear.z) > 54)
                continue;
            const auto &m = d.pose;
            vec3 relative = m.v - wind - motion;
            if (d.heli())
                rotors.add(m.world({0, 10, 0}) - ear, relative, right, forward, m.throttle);
            else if (d.compact())
                fans.add(m.world({0, -1.5f, 0}) - ear, relative, right, forward, m.throttle);
            else
                for (float x : {-5.28f, 5.28f}) {
                    if (d.sheared * x > 0)
                        continue;
                    // The damaged nacelle winds down on its own side. After
                    // release the remaining turbine still follows the plane.
                    float load = d.mounting * x > 0 ? 1.f - ease(d.stress) : 1.f;
                    jets.add(m.world({x, -2.64f, 2.8f}) - ear, relative, right, forward, m.throttle * load, load);
                }
        }
        if (g.hasTanker()) {
            const vec3 plane = g.tankerOrigin();
            for (float x : {-7.1f,7.1f})
                jets.add(plane + vec3(x,-3.9f,-1.4f) - ear, -motion, right, forward, .95f);
            jets.add(plane + vec3(g.tankerSide()*17.15f,-10.7f,35.86f) - ear, -motion, right, forward, .72f);
        }
        // Keep the captured gunship separate from passing convoy rotors.
        // Match the model origin in drawLift and the hub in rotorcraft().
        // The door gunner hears the hub inboard. The pilot sits below it.
        if (g.flyingLift() || ((g.peerLive || g.team.bridge) && g.team.other.role == Game::Team::Pilot)) {
            const auto &seat = g.flyingLift() ? g.team.seat : g.team.other;
            const auto origin = g.flyingLift() ? g.p : g.peerPos;
            const auto hub = origin + seat.rotation() * vec3(0, 3.22f, 1.45f);
            Group lift;
            lift.add(hub - ear, seat.v - motion, right, forward, sat(.57f + .043f * seat.v.y));
            const float cabin = g.flyingLift() ? .64f : 1.f;
            const float power = lift.load();
            liftRotor.play(a_blade, (.26f + .13f * power) * cabin * lift.presence(),
                           lift.side(), (.86f + .18f * power) * lift.pitch(), 5);
            liftPower.play(a_turbine, (.073f + .054f * power) * cabin * lift.presence(),
                           lift.side() * .62f, (.70f + .21f * power) * lift.pitch(), 6);
        } else {
            liftRotor.target = liftPower.target = 0;
        }
        // The old proximity inputs include wrecks and count compact planes as
        // full-size jets. Gate those layers against surviving engine groups.
        jetMixGoal = sat(4 * jets.level + .22f * fans.level);
        rotorMixGoal = sat(4 * rotors.level);
        jetPanGoal = jets.side();
        rotorPanGoal = rotors.side();
        jetRateGoal = jets.pitch();
        rotorRateGoal = rotors.pitch();
        // Track the actual field the simulation grants, including its
        // short release envelope, rather than approximating boost by speed.
        float field = ease(g.currentFX / .24f);
        float plume = g.current == Game::Exhaust ? field : 0;
        float wash = g.current == Game::Wash ? field : 0;
        float lift = (g.current == Game::Wake || g.current == Game::Thermal) ? field : 0;
        float rise = g.current == Game::Thermal ? field * sat(g.velocity.y / 16.f) : 0;
        float tow = g.current == Game::Draft ? field * g.draft : 0;
        float dive = sat(-g.velocity.y / 23.f);
        float pace = sat(g.speed / 36.f);
        bool cabin = g.inCabin() || g.flyingLift();
        shieldGoal = cabin ? .14f : (1 - .37f * g.slidePose) * (1 - .56f * tow);
        // Incoming air comes from the opposite side to the lateral impulse.
        const float crosswind = g.gust() / 10.8f;
        biasGoal = .32f * clamp(glm::dot(wind + motion, right) / cruise, -1.f, 1.f)
                   - .29f * crosswind * right.x;
        // A sheltered racer hears less buffeting. The loaded fabric of a
        // gliding suit, the blade slap and the hot plume are separate cues.
        float pressure =
            .15f * pace + .21f * dive + .075f * g.diving + (.046f * g.stormStrength() + .07f * abs(crosswind));
        buffeting.play(a_buffet, pressure * shieldGoal, biasGoal, .8f + .48f * pace + .32f * dive, 3);
        cloth.play(a_fabric, (.105f * g.gliding + .23f * lift + .13f * tow) * (cabin ? 0.f : 1.f),
                   -.55f * biasGoal, .82f + .24f * pace + .24f * lift + .16f * rise, 1);
        slap.play(a_wash, .34f * wash, .4f * rotorPanGoal, 1.08f + .21f * wash, 0);
        roar.play(a_plume, (.08f + .1f * jets.load()) * jets.presence() + .29f * plume, jetPanGoal,
                  (.92f + .22f * jets.load() + .53f * g.heat) * jetRateGoal, 2);
        vanes.play(a_blade, .17f * rotors.presence(), rotorPanGoal,
                   (.87f + .14f * rotors.load()) * rotorRateGoal, 1);
        turbine.play(a_turbine, .185f * fans.presence(), fans.side(),
                     (1.29f + .18f * fans.load()) * fans.pitch(), 4);
    }

    void mix(float &l, float &r, float blades, float engine, float leftWind, float rightWind) {
        jetPan += (jetPanGoal - jetPan) * .0016f;
        rotorPan += (rotorPanGoal - rotorPan) * .0016f;
        jetRate += (jetRateGoal - jetRate) * .0009f;
        rotorRate += (rotorRateGoal - rotorRate) * .0009f;
        shield += (shieldGoal - shield) * .0008f;
        bias += (biasGoal - bias) * .0016f;
        jetMix += (jetMixGoal - jetMix) * .0008f;
        rotorMix += (rotorMixGoal - rotorMix) * .0008f;
        engine *= jetMix;
        blades *= rotorMix;
        l += .7f * (blades * (1 - rotorPan) + engine * (1 - jetPan) + shield * leftWind * (1 - bias));
        r += .7f * (blades * (1 + rotorPan) + engine * (1 + jetPan) + shield * rightWind * (1 + bias));
        buffeting.mix(l, r);
        cloth.mix(l, r);
        slap.mix(l, r);
        roar.mix(l, r);
        vanes.mix(l, r);
        turbine.mix(l, r);
        liftRotor.mix(l, r);
        liftPower.mix(l, r);
        for (auto &pass : couriers)
            pass.mix(l, r);
    }
};
