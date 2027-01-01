// The last crossing pits the convoy against a flying fortress. The two
// shield aircraft have independent hit boxes. Shutting them down reveals
// the core, then the ship jettisons its wings and presses in for a last pass.
void Game::deployBoss() {
    if(flagship || bossDown) return;
    auto *hull=spawn(Cathedral,1,90);
    if(!hull) return;
    if (linked) hull->encounter = 0;
    flagship=true;
    bossPhase=1;
    hull->start=hull->pos=p+vec3(3,14,-83);
    hull->volley=2.2f;
    hull->pistol=5.f;
    for(float side:{-1.f,1.f}) if(auto *e=spawn(Relay,side,90)){
        e->start=e->pos=hull->pos+vec3(side*9,-1,2);
        if (linked) e->encounter = side < 0 ? 1 : 2;
        e->boarded=true;
    }
}
void Game::heavyTick(Enemy &e) {
    constexpr float dt=timestep;
    const float step = attackStep();
    float t=e.age, s=e.side;
    e.pos+=wind*dt;
    e.shot+=wind*dt;
    e.muzzle=max(0.f,e.muzzle-dt);
    vec3 centre=p+vec3(0,.9f,0);
    if(e.kind==Relay){
        if(e.boarded) {
            for(const auto &h:foes) if(h.kind==Cathedral && h.hp>0) {
                vec3 wing=h.pos+vec3(s*(8.1f+.95f*sinf(t*1.6f)),-2.25f+s*sinf(1.7f*t),3.7f);
                e.pos=glm::mix(e.start,wing,ease(t/1.03f));
                e.shot=h.pos;
                e.locked=true;
            }
        } else {
            // A relay in the wild siphons Time Slip, then sails past.
            vec3 perch=centre+vec3(s*(5.2f+1.4f*cosf(t*2)),3.f+sinf(t*2),-13);
            if(t<5.4f) {
                e.pos=glm::mix(e.start,perch,ease(t/1.42f));
                e.shot=centre;
                e.locked=t>1.5f;
                if(e.locked && dashLeft<=0) yb=max(0.f,yb-.45f*step);
            } else {
                e.locked=false;
                e.pos+=vec3(s*20,13,16)*step;
                if(t>7.5f) e.hp=0;
            }
        }
        e.bank=s*.3f*sinf(t*3);
        return;
    }
    if (e.pattern == Enemy::Pressure) {
        // Hold the marked height even in mid-air. A runner above the crest
        // or below the skirt is clear. Test the swept radial gap so a fast
        // pass through the moving front still counts.
        e.waveAge += step;
        const vec3 d = p - e.aim;
        const float gap = glm::length(vec2(d.x, d.z)) - e.radiusAt(e.waveAge);
        if (e.waveAge > Enemy::waveEnd)
            e.pattern = Enemy::Ordinary;
        else if (e.waveAge >= Enemy::waveDelay &&
                 min(gap, e.waveGap) <= Enemy::waveWidth && max(gap, e.waveGap) >= -Enemy::waveWidth &&
                 d.y <= Enemy::waveTop && d.y + eyeHeight() + .22f >= Enemy::waveBottom) {
            if (dashLeft <= 0)
                hitRunner(e);
            e.pattern = Enemy::Ordinary;
        }
        e.waveGap = gap;
    }
    const bool boss=e.kind==Cathedral;
    if(boss) {
        const int phase=bossShielded()?1:e.hp>14?2:3;
        if(phase!=bossPhase){
            bossPhase=phase;
            flags|=Snap;
            e.pistol=.65f;
            for(float side:{-1.f,1.f}) explode(e.pos+vec3(side*5,0,0),1.25f);
        }
        float rush=phase==3?1.f:0.f;
        vec3 track=centre+vec3((5+3*rush)*sinf((.64f+rush*.38f)*t),6.f+1.2f*sinf(1.4f*t),-22.f+6*rush+2.f*cosf(t));
        e.pos=glm::mix(e.start,track,ease(t/2.1f));
        e.bank=.13f*cosf(t*1.3f);
        e.pitch=-.065f+.044f*sinf(1.7f*t);
        e.pistol-=step;
        if(e.pistol<=0) {
            // Threats enter from their normal ingress or visibly detach
            // from a launch rail. No damage on the spawning tick.
            // The flagship and both shield relays are mandatory. Only
            // reinforcements follow the selected enemy density.
            int count = waveSize(1);
            if (count && phase == 2)
                spawn(Dart, -s, 5.4f, true);
            else if (count) {
                if (auto *drone = spawn(phase == 3 ? Scythe : Hornet, s, 3.8f))
                    drone->start = drone->pos = e.pos + vec3(5.2f * s, -1, 1);
            }
            if (count > 1) {
                if (auto *escort = spawn(Hornet, -s, 4.42f))
                    escort->start = escort->pos = e.pos + vec3(-5.2f * s, -1, 1);
            }
            e.side=-s;
            e.pistol=phase==3?4.1f:5.7f;
        }
    } else {
        vec3 perch=centre+vec3(s*(8+2*sinf(t)),9+cosf(1.6f*t),-16);
        if(t<6.2f) e.pos=glm::mix(e.start,perch,ease(t/1.34f));
        else {
            e.pos+=vec3(s*23,8,14)*step;
            e.locked=false;
            e.bank=s*.65f;
            if(t>8.3f) e.hp=0;
            return;
        }
        if(e.volley==0) e.volley=1.44f;
    }
    e.yaw=atan2f(e.pos.x-centre.x,e.pos.z-centre.z);
    // Shell locks to a predicted point, then inherits wind only. The
    // circle's radius and contact volume agree in world units.
    e.volley-=step;
    if(!e.locked && e.volley<=0 && (boss || t<5.f)){
        e.locked=true;
        if (!boss && advancedAttacks()) {
            e.pattern = Enemy::Fuse;
            e.waveAge = 0;
        }
        e.aim = centre + (aggressive() ? lead((boss && bossPhase == 3 ? .76f : 1.04f) * .96f)
                                       : vec3(velocity.x, 0, velocity.z) * .58f);
        e.shot=e.pos;
        e.volley=boss && bossPhase==3?.76f:1.04f;
        e.duration=t+e.volley;
        e.muzzle=.14f;
        flags|=Volley;
    } else if(e.locked && e.volley<=0) {
        e.locked=false;
        explode(e.aim,1.52f);
        if (glm::distance(centre, e.aim) < Enemy::shellRadius && dashLeft <= 0) {
            hitRunner(e);
            e.pattern = Enemy::Ordinary;
        } else if (e.pattern == Enemy::Fuse) {
            e.pattern = Enemy::Pressure;
            e.waveAge = 0;
            e.waveGap = glm::length(vec2(p.x - e.aim.x, p.z - e.aim.z)) - Enemy::shellRadius;
        }
        e.volley=boss ? (bossPhase==1?1.8f:bossPhase==2?1.23f:.72f) : 1.36f;
    }
}
