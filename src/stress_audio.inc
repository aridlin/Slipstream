// A damaged hull warns before it separates. The groan follows the weak
// engine mount and the falling whistle follows the parts after separation.
#define FRACTURE_CLIP(name) const Clip b_##name{packed::audio_b_##name.samples(), packed::audio_b_##name.frames, 1}
FRACTURE_CLIP(strain);
FRACTURE_CLIP(rivet);
FRACTURE_CLIP(crack);
FRACTURE_CLIP(shear);
FRACTURE_CLIP(scatter);
FRACTURE_CLIP(dive);
#undef FRACTURE_CLIP

struct HullAudio {
    Mechanism strain, hull, fall;
    Hit rivet, crack, shear, scatter;

    static vec3 fault(const Craft &d) {
        // Place the sound at the visible fault in stressTrail().
        if (d.mounting)
            return d.hub(d.mounting);
        return d.pose.world(d.compact() ? vec3(1.43f * d.tear, -.61f, 1.9f)
                                        : vec3(5.28f * d.tear, -2.66f, -3.48f));
    }
    static float reach(float distance) {
        return sat((154.f - distance) / 42.f) / (1.f + .023f * distance);
    }

    // One foreground source for each stage. A convoy-wide chain reaction
    // must not steal gun and warning voices or stack a dozen equal blasts.
    struct Source {
        float gain = 0, pan = 0, range = 0, rateScale = 1;
        void offer(const Game &g, vec3 point, float level, float speed) {
            float distance = glm::distance(g.p, point);
            level *= reach(distance);
            if (level > gain) {
                gain = level;
                pan = bearing(g, point);
                range = distance;
                rateScale = speed;
            }
        }
        Hit sound(const Clip &clip, float volume, float pitch, float delay = 0) const {
            return {&clip, 0, increment * pitch * rateScale, volume * gain, pan,
                    int((min(range / 343.f, .105f) + delay) * rate)};
        }
    };

    // Distinguish the structural Snap from a launcher catch or a pickup.
    // Called at the physics rate so even a direct hit between frames sounds.
    bool event(const Game &g, float &duck) {
        Source initial, seam, breakage;
        bool snapped = false;
        for (const auto &d : g.fleet) {
            if (d.wreck >= 0) {
                if ((g.flags & Detonation) && d.wreck == 0)
                    breakage.offer(g, fault(d), 1, d.compact() ? 1.14f : .91f);
                continue;
            }
            if (!d.stress)
                continue;
            const float previous = d.stress - d.stressRate * timestep;
            const float pitch = d.compact() ? 1.13f : .94f;
            if ((g.flags & Stress) && previous <= .0011f)
                initial.offer(g, fault(d), 1, pitch);
            if ((g.flags & Snap) && d.stress >= .58f && previous < .58f) {
                seam.offer(g, fault(d), 1, pitch);
                snapped = true;
            }
        }
        if (g.flags & Detonation)
            for (const auto &s : g.sections)
                if (s.live() && s.glide.z < 0 && s.age == 0)
                    breakage.offer(g, s.pose.p, 1, .95f);
        if (initial.gain)
            rivet = initial.sound(b_rivet, .49f, .72f);
        if (seam.gain)
            crack = seam.sound(b_crack, .55f, .87f);
        if (breakage.gain) {
            shear = breakage.sound(b_shear, .31f, .80f, .033f);
            scatter = breakage.sound(b_scatter, .29f, 1.27f, .27f);
        }
        duck = max(duck, max(.42f * initial.gain, .54f * seam.gain));
        return snapped;
    }

    void track(const Game &g) {
        Source bending, wreck, falling;
        for (const auto &d : g.fleet) {
            if (d.wreck < 0 && d.stress > 0) {
                float t = d.stress;
                bending.offer(g, fault(d), (.23f + .19f * t) * ease(t / .12f), .51f + .35f * t);
            } else if (d.wreck >= 0 && d.wreck < 3.2f) {
                float t = d.wreck;
                wreck.offer(g, d.pose.p, .18f * ease((t - .25f) / .64f) * ease((3.2f - t) / 1.44f),
                              1.24f - .17f * t);
            }
        }
        for (const auto &s : g.sections) {
            if (!s.live() || s.kind == Section::Courier)
                continue;
            // A runner on the section gets an early hiss as the lift goes.
            float t = s.age - s.stall;
            float amount = ease((t + .56f) / .84f) * ease((1.7f - t) / .90f);
            if (amount <= 0)
                continue;
            vec3 direction = s.pose.p - g.p;
            vec3 relative = s.pose.v - wind - g.carry - g.velocity;
            float radial = glm::dot(relative, direction) / max(1.f, glm::length(direction));
            float doppler = 343.f / (343.f + clamp(radial, -52.f, 65.f));
            float pitch = (s.kind == Section::Wing ? 1.34f : 1.1f) - .32f * t;
            falling.offer(g, s.pose.p, .24f * amount, pitch * doppler);
        }
        strain.follow(bending.gain, bending.rateScale, bending.pan);
        // Keep the body and the loose sections independent as they overtake
        // one another. Avoid a sudden jump from the hull dive to wing stall.
        hull.follow(wreck.gain, wreck.rateScale, wreck.pan);
        fall.follow(falling.gain, falling.rateScale, falling.pan);
    }

    void mix(float &l, float &r) {
        strain.mix(b_strain, l, r, .00084f);
        hull.mix(b_dive, l, r, .00052f);
        fall.mix(b_dive, l, r, .00052f);
        rivet.mix(l, r);
        crack.mix(l, r);
        shear.mix(l, r);
        scatter.mix(l, r);
    }
};
