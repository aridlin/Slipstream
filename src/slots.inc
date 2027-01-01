// Campaigns share controls, school results and non-campaign modes only.
std::string campaigns, slotMarker;
std::array<std::string,3> slotStamps;
bool invalidMarker=false;

campaignSave::Snapshot inspectSlot(int index) const {
    campaignSave::Snapshot snapshot;
    if (campaigns.empty()) snapshot.info.damaged=true;
    else snapshot.read({campaigns,index}, hud.settings.rules.peaceful);
    return snapshot;
}
void bindSlot(int index, const campaignSave::Snapshot &source) {
    campaignSave::Files paths(campaigns,index);
    auto &panel=hud.slots;
    panel.current=index;
    scorePath=paths.times;
    logPath=paths.book;
    checkpointFile=paths.bank;
    suitFile=paths.suit;
    bookDirty=false;
    scores.clear();
    hud.wardrobe={};
    hud.hasSave=false;
    hud.savedStage=1;
    hud.saveFailed=source.info.damaged;
    if (source.info.damaged) {
        log={};
        savedRun={};
        account={};
        world.suitDesign=0;
        return;
    }
    log=source.book;
    savedRun=source.state;
    account=savedRun.account;
    hud.hasSave=source.info.active;
    hud.savedStage=source.info.stage;
    bookDirty=source.mirrorBehind;
    persistBook();
    readScores();
    readSuit();
}
void loadCampaigns(const std::string &folder) {
    campaigns=folder;
    slotMarker=campaignSave::file(campaigns,0,"campaign-slot-v1");
    int index=campaignSave::preference(slotMarker);
    invalidMarker=index<0;
    if(invalidMarker) index=0;
    // A profile may predate slots or be missing only its settings. Keep
    // privacy opt-ins independent of the currently selected campaign.
    campaignSave::Files paths(campaigns,index);
    logPath=paths.book;
    scorePath=paths.times;
    checkpointFile=paths.bank;
    bool seen=invalidMarker;
    for(int i=0;i<3;i++) {
        campaignSave::Files files(campaigns,i);
        if(!files.refreshAll()) seen=true;
        for(const auto *name:{&files.bank,&files.book,&files.times,&files.suit}) {
            std::error_code ec;
            if(std::filesystem::exists(savefile::path(*name),ec) || ec) seen=true;
        }
    }
    loadTheme(seen);
    bindSlot(index,inspectSlot(index));
    if(invalidMarker) { hud.hasSave=false; hud.saveFailed=true; }
}
void refreshSlots() {
    for(int i=0;i<3;i++) {
        auto slot=inspectSlot(i);
        hud.slots.rows[i]=slot.info;
        slotStamps[i]=std::move(slot.stamp);
    }
}
void resetSlotInput() {
    hud.hot=None;
    hud.command.clear();
    hud.controller.pointer=false;
    hud.controller.targets.clear();
    cancelReset();
}
void openSlots(bool launch) {
    auto &p=hud.slots;
    if (mode!=Mode::Menu || p.open || p.disabled || hud.school.open || hud.wardrobe.open ||
        hud.trial.open || hud.planner.open || hud.room.active() || hud.settings.open ||
        hud.console.open || hud.console.practice || world.opening>=0 || world.room>=0) return;
    refreshSlots();
    p.index=p.current;
    p.open=true;
    p.launch=launch;
    p.confirm=false;
    p.error.clear();
    // Prefer a fresh slot over replacing a flight with the first Enter.
    if(launch && (p.rows[p.index].active || p.rows[p.index].damaged))
        for(int i=0;i<3;i++)
            if(!p.rows[i].used && !p.rows[i].damaged) { p.index=i; break; }
    if(p.rows[p.index].damaged) p.error="Cannot read this slot. Check storage.";
    else if(invalidMarker && !launch) p.error="Choose a slot to restore your selection.";
    resetSlotInput();
}
void closeSlots() {
    auto &p=hud.slots;
    p.open=p.confirm=p.launch=false;
    p.error.clear();
    resetSlotInput();
}

void startSelectedFlight() {
    // Resume, retries, Endless, the Rookfall reveal and returning pilots
    // keep their direct paths. Only offer practice on a fresh first flight.
    if(!testing && !skipWarmUp && hud.offerIntro && !hud.console.practice &&
       !game.rules.peaceful && !game.run.book.bestStage && !hud.school.cleared()) {
        startOffer(true);
        return;
    }
    if(!testing) world.opening=0;
    if(!hud.console.practice) telemetry.start(game);
    setMode(Mode::Running);
}

// Validate the same target the player saw, then commit the new launch and
// its bank as a single revision. Never clear a run in preparation for a write.
void chooseSlot(int index, bool launch, bool replacing) {
    auto &p=hud.slots;
    auto target=inspectSlot(index);
    auto error=[&](const std::string &message) {
        if(!p.open) openSlots(launch);
        p.index=index;
        p.confirm=false;
        refreshSlots();
        p.error=message;
        resetSlotInput();
    };
    if(target.info.damaged) {
        error("Cannot read this slot. Check storage.");
        return;
    }
    if((p.open && slotStamps[index]!=target.stamp) ||
       (!p.open && (target.state.sourceBytes!=savedRun.sourceBytes || invalidMarker)) ||
       (launch && target.info.active && !replacing)) {
        error("Save changed. Check the slot before retrying.");
        return;
    }
    // A normal start in an unchanged slot does not update the preference.
    int old=campaignSave::preference(slotMarker);
    bool changed=old!=index;
    if(changed && !savefile::write(slotMarker,campaignSave::marker(index))) {
        error("Cannot select this slot. Check storage.");
        return;
    }
    if(launch) {
        checkpoint::State fresh;
        fresh.active=true;
        fresh.account=target.state.account;
        fresh.revision=target.state.revision;
        fresh.sourceBytes=target.state.sourceBytes;
        fresh.difficulty=game.difficulty;
        fresh.run=rollRun(game.run.root,target.book,fresh.account);
        fresh.run.newLeg();
        if(!fresh.write(campaignSave::Files(campaigns,index).bank)) {
            if(changed && old>=0 && campaignSave::preference(slotMarker)==index &&
               !savefile::write(slotMarker,campaignSave::marker(old))) invalidMarker=true;
            error("Save failed. Check storage or other sessions.");
            return;
        }
        target.state=fresh;
        target.info.active=true;
        target.info.stage=1;
    }
    invalidMarker=false;
    closeSlots();
    bindSlot(index,target);
    if(launch) {
        rewind.reset();
        game.rules=hud.settings.rules;
        game.stage(savedRun.run,savedRun.difficulty);
        game.attempt=1;
        startSelectedFlight();
    } else {
        begin(game.run.root,game.difficulty);
    }
}

void slotAction(int id) {
    auto &p=hud.slots;
    if(!p.open) {
        if(id==SlotOpen) openSlots(false);
        return;
    }
    resetSlotInput();
    if(p.confirm) {
        if(id==SlotReplace) chooseSlot(p.index,true,true);
        else if(id==SlotBack || id==SlotChoose) p.confirm=false;
        return;
    }
    if(id==SlotBack) {closeSlots();return;}
    if(id>=SlotFirst && id<=SlotLast) {
        p.index=id-SlotFirst;
        p.error=p.rows[p.index].damaged?"Cannot read this slot. Check storage.":"";
        return;
    }
    if(id==SlotGuest && p.launch && !p.error.empty()) {
        closeSlots();
        sandbox();
        begin(game.run.root,game.difficulty);
        startSelectedFlight();
        return;
    }
    if(id!=SlotChoose || p.rows[p.index].damaged) return;
    p.error.clear();
    if(p.launch && p.rows[p.index].active) {
        p.confirm=true;
        return;
    }
    chooseSlot(p.index,p.launch,false);
}
void slotKey(SDL_Keycode k) {
    auto &p=hud.slots;
    if(k==SDLK_ESCAPE || k==SDLK_BACKSPACE || k==SDLK_l) act(SlotBack);
    else if(k==SDLK_RETURN || k==SDLK_KP_ENTER || k==SDLK_SPACE)
        act(p.confirm ? SlotBack : p.launch && !p.error.empty() ? SlotGuest : SlotChoose);
    else if(p.confirm) {
        if(k==SDLK_y) act(SlotReplace);
    } else if(k==SDLK_UP || k==SDLK_w || k==SDLK_LEFT) act(SlotFirst+(p.index+2)%3);
    else if(k==SDLK_DOWN || k==SDLK_s || k==SDLK_RIGHT) act(SlotFirst+(p.index+1)%3);
    else if(k>=SDLK_1 && k<=SDLK_3) act(SlotFirst+int(k-SDLK_1));
    else if(k==SDLK_F9) togglePortrait();
}
