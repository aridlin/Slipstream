#ifdef SLIPSTREAM_LOCAL_MOVIE
struct Clip {
    ReplayExport writer;
    Sound audio;
    ReplayTape::Cursor head;
    std::vector<unsigned char> pixels;
    std::vector<float> samples;
    int width=0, height=0, frame=0, next=0, made=0, count=0, restore=0;
};
std::unique_ptr<Clip> clip;
void stopClip(const std::string &message) {
    auto &v=hud.reel;
    v.message=message;
    v.exporting=false;
    v.playing=false;
    if (clip) {
        review.seek(v,clip->restore);
        clip.reset();
    }
}
void startClip() {
    auto &v=hud.reel;
    const auto *dir=std::getenv("SLIPSTREAM_CLIP_DIR");
    if (clip || !v.open || !dir || !*dir) return;
    auto job=std::make_unique<Clip>();
    auto &c=*job;
    SDL_GL_GetDrawableSize(window,&c.width,&c.height);
    c.width&=~1;
    c.height&=~1;
    v.clean=false;
    v.playing=false;
    if (c.width<64 || c.height<64 || c.width>4096 || c.height>4096) {
        v.message="RESIZE WINDOW BEFORE EXPORT";
        return;
    }
    if (!c.audio.openBounce()) {v.message="AUDIO MIXER UNAVAILABLE";return;}
    c.audio.volumes(muted?0.f:hud.settings.master,0,hud.settings.effects,0,hud.settings.mix);
    c.pixels.resize(4*c.width*c.height);
    c.count=int(std::ceil((v.last+1)*60./(ReplayTape::hz*v.speeds[v.rate])));
    if(c.count>14400) {v.message="OVER 4 MIN   /   INCREASE SPEED";return;}
    c.samples.resize(size_t(c.count)*800*2);
    if (!c.writer.open(dir,c.width,c.height,c.count)) {
        v.message=c.writer.message;
        std::cerr<<c.writer.message<<'\n';
        return;
    }
    c.restore=v.tick;
    v.exporting=true;
    v.message="SAVING   0%";
    review.dragging=review.scrubbing=false;
    clip=std::move(job);
}
// Do one output frame per event loop pass. The encoder reads the clean
// backbuffer before the transport is drawn. No desktop or other apps enter it.
void movieFrame(int w,int h) {
    auto &v=hud.reel;
    auto &c=*clip;
    if (c.width!=(w&~1) || c.height!=(h&~1)) {
        stopClip("WINDOW RESIZED   /   SAVE CANCELLED");
        return;
    }
    const double speed=v.speeds[v.rate];
    int tick=int(std::lround(c.frame*speed*ReplayTape::hz/60.));
    review.seek(v,tick);
    review.render(v,world,c.width,c.height);
    glReadPixels(0,0,c.width,c.height,GL_RGBA,GL_UNSIGNED_BYTE,c.pixels.data());
    if (glGetError()!=GL_NO_ERROR || !c.writer.writeFrame(c.pixels.data())) {
        std::cerr<<c.writer.message<<'\n';
        stopClip("SAVE FAILED   /   CHECK DISK AND FFMPEG");
        return;
    }
    // Advance the separate mixer exactly once per source tick. Render
    // a variable number of audio samples so 144 Hz never drifts at 48 kHz.
    ++c.frame;
    const int end=c.count*800;
    while (c.next<=v.last && c.made<c.frame*800) {
        review.tape.seek(c.next,c.head);
        ++c.next;
        int target=c.next==v.last+1?end:
            std::min(end,int(std::lround(c.next*48000./(ReplayTape::hz*speed))));
        c.audio.bounce(c.head.game(),c.samples.data()+2*c.made,target-c.made);
        c.made=target;
    }
    if (c.frame==c.count) {
        if (c.made==end && c.writer.finish(c.samples.data(),end)) {
            std::cout<<"Clip saved to "<<c.writer.path<<'\n';
            stopClip("MP4 SAVED");
        } else {
            std::cerr<<c.writer.message<<'\n';
            stopClip("SAVE FAILED   /   CHECK DISK AND FFMPEG");
        }
    } else {
        v.message="SAVING   "+std::to_string(100*c.frame/c.count)+"%";
    }
}
#endif
