// Exercise the real title, checkpoint writer, shop, browser-independent
// migration and SDL event handlers with a disposable Unicode profile.
#define main archivedGame
#include "main.cpp"
#undef main
#include "virtual_pad.hpp"
#include <cassert>
#include <filesystem>

static std::string bytes(const std::string &name) {
    std::ifstream in(savefile::path(name),std::ios::binary);
    assert(in);
    return {std::istreambuf_iterator<char>(in),{}};
}

// Called in new processes only by slots_boot.py. Exercise the normal init
// branch (including SDL_GetPrefPath) without reaching the user's profiles.
static void coldBoot(const std::string &kind, bool load) {
    namespace fs=std::filesystem;
    assert(std::string(SDL_getenv("SDL_VIDEODRIVER"))=="offscreen");
    assert(std::string(SDL_getenv("SDL_AUDIODRIVER"))=="dummy");
    const auto root=fs::canonical(SDL_getenv("XDG_DATA_HOME"));
    assert(root==fs::canonical(SDL_getenv("HOME")) && root.parent_path()==fs::canonical("work"));
    assert(root.filename().string().starts_with("cold-slots-"));
    const bool story=kind!="standalone";
    App a;
    a.preview=kind=="preview";
    a.storyMenu=story;
    int slot=story ? (a.preview ? 1 : 2) : 0;
    const auto campaignDir=root/"Aridlin"/(slot==1?"Slipstream-095-test-preview":
                                    slot==2?"Slipstream-095-test-story":"Slipstream-095-test");
    a.init(8100+slot,1,false,story);
    assert(fs::equivalent(campaignDir,savefile::path(a.campaigns)));
    assert(a.hud.hasSave==load && !a.hud.saveFailed);
    if(!load && slot) {
        a.keydown(SDLK_l);
        a.keydown(SDLK_1+slot);
        a.keydown(SDLK_RETURN);
    }
    assert(a.hud.slots.current==slot && a.mode==Mode::Menu);
    auto file=campaignSave::Files(a.campaigns,slot).bank;
    assert(a.checkpointFile==file);
    if(!load) assert(!fs::exists(savefile::path(file)));
    a.act(a.hud.hasSave?ContinueRun:Play);
    // Only the standalone profile's first fresh campaign gets a briefing.
    // Neither host mode nor a cold resume may interpose it.
    assert(a.hud.offer.active()==(!load && !story));
    if(a.hud.offer.active()) {
        const auto created=bytes(file);
        a.keydown(SDLK_ESCAPE);
        assert(a.hud.offer.choice());
        a.keydown(SDLK_n);
        assert(a.hud.offer.active() && !a.hud.offer.choice());
        a.keydown(SDLK_ESCAPE);
        assert(!a.hud.offer.active() && bytes(file)==created);
    }
    assert(a.mode==Mode::Running && !a.hud.saveFailed && a.hud.hasSave);
    assert(a.savedRun.run.root==uint32_t(8100+slot) && a.savedRun.revision==1);
    if(!load) {
        assert(a.world.opening==0);
        a.keydown(SDLK_SPACE);
    }
    assert(a.world.opening<0);
    a.frame();
    assert(glGetError()==GL_NO_ERROR);
    std::cout<<"PASS cold "<<(load?"resume ":"start ")<<kind<<" / slot "<<slot+1<<"\n";
}

int main(int argc, char **argv) {
    if(argc==3) {
        coldBoot(argv[1], std::string(argv[2])=="load");
        return 0;
    }
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
    App a;
    a.portraitCheck=true;
    a.init(77,1,true);
    assert(std::string(SDL_GetCurrentVideoDriver())=="offscreen");
    std::cout.setf(std::ios::unitbuf);
    const std::string dir="work/slots-Łódź-東京-"+std::to_string(savefile::processId())+"/";
    assert(std::filesystem::create_directories(savefile::path(dir)));
    campaignSave::Files one(dir,0),two(dir,1),three(dir,2);
    assert(one.bank==dir+"bko-v1.save" && one.book==dir+"beacon-v1.txt");
    assert(two.bank==dir+"bko-v1-2.save" && three.book==dir+"beacon-v1-3.txt");
    a.themePath=dir+"theme.txt"; a.schoolFile=dir+"school-v1.txt";
    const std::string fixture=
        "SLIP-BKO 1 87 418 0 4144515155\n"
        "SLIP-RUN 2 4081411448 2 1 3 0 0 0 0 0 0 0 0 0 3 3 0 0 0 1 0 1 0 0 0 0 0 0 0 13 0 0 0 0 0 2 7 0 1906692518\n";
    assert(savefile::write(one.bank,fixture));
    assert(savefile::write(one.times,"7 12.5\n"));
    auto &s=a.hud.slots;
    auto key=[&](SDL_Keycode k) { a.keydown(k); };
    auto shot=[&](const std::string &id) {
        a.frame("work/slots-"+id+".png");
        assert(glGetError()==GL_NO_ERROR);
    };
    auto boot=[&] {
        assert(a.mode==Mode::Menu && !s.open);
        a.loadCampaigns(dir);
        a.begin(77,1);
        assert(!a.hud.settings.sharing);
    };
    auto home=[&] {
        a.act(Home);
        assert(a.mode==Mode::Menu && !s.open);
    };
    auto pick=[&](int i) {
        key(SDLK_l);
        assert(s.open && !s.launch);
        key(SDLK_1+i); key(SDLK_RETURN);
        assert(!s.open && s.current==i && a.mode==Mode::Menu);
    };
    SDL_SetWindowSize(a.window,1440,810);
    boot();
    assert(s.current==0 && a.hud.hasSave && a.hud.savedStage==3 && a.account.balance==418);
    assert(a.scores.at(7)==12.5f && a.savedRun.revision==87);
    key(SDLK_l); a.act(Play); a.act(SchoolOpen); a.act(Endless);
    key(SDLK_F1); key(SDLK_F8); key(SDLK_BACKQUOTE); key(SDLK_p);
    assert(s.open && !s.launch && !a.hud.settings.open && !a.hud.room.active());
    assert(!a.hud.school.open && !a.hud.console.open && !a.hud.reel.open);
    key(SDLK_DOWN);key(SDLK_ESCAPE);
    assert(!s.open && s.current==0 && !std::filesystem::exists(a.slotMarker));
    key(SDLK_c);
    assert(a.mode==Mode::Running && a.game.run.stage==3 && a.game.difficulty==2);
    assert(a.game.run.tender==0xf3456578u && a.game.run.walletPLN()==13*bank::groszPerDollar+7);
    home();
    assert(bytes(one.bank)==fixture);
    key(SDLK_j);
    assert(s.open && s.launch && s.index==1 && !s.confirm && !s.rows[1].used);
    key(SDLK_1);key(SDLK_RETURN);
    assert(s.confirm);
    shot("replace");
    key(SDLK_RETURN);
    assert(s.open && !s.confirm);
    key(SDLK_y); key(SDLK_ESCAPE);
    assert(!s.open && bytes(one.bank)==fixture);
    std::cout<<"PASS untouched v2 profile, restore, modal shortcuts and safe default.\n";

    // Entering another campaign must rebuild the ledger, loadout, scores,
    // suit and selected path. An in-game bank transaction should survive.
    const auto posted=a.game.run.root;
    key(SDLK_j);key(SDLK_RETURN);
    assert(s.current==1 && !s.open && a.mode==Mode::Running && a.checkpointFile==two.bank);
    assert(a.savedRun.run.root==posted && a.savedRun.revision==1 && a.account.balance==0);
    assert(a.scores.empty() && a.world.suitDesign==0 && bytes(one.bank)==fixture);
    a.game.run.settle(Run::Power);
    a.game.elapsed=a.game.time=10;
    a.game.started=a.game.won=true;
    a.finish();
    assert(a.mode==Mode::Shop && a.transact(bko::Deposit,125));
    auto wallet=a.game.run.walletPLN();
    auto state=bytes(two.bank);
    auto mirror=bytes(two.book);
    assert(bytes(a.slotMarker)=="SLOT1 2\n");
    home(); boot();
    assert(s.current==1 && a.hud.hasSave && a.account.balance==125);
    key(SDLK_RETURN);
    assert(a.mode==Mode::Shop && a.game.run.walletPLN()==wallet && bytes(two.bank)==state);
    a.act(Depart);
    assert(a.game.run.stage==2);
    a.game.elapsed=a.game.time=10;
    a.game.started=a.game.won=true;
    a.finish();
    assert(a.mode==Mode::Supplies);
    home(); boot(); key(SDLK_c);
    assert(a.mode==Mode::Supplies && a.account.balance==125);
    home();
    state=bytes(two.bank);mirror=bytes(two.book);
    assert(savefile::remove(two.book));
    pick(0);
    key(SDLK_l); key(SDLK_2); key(SDLK_ESCAPE);
    assert(!std::filesystem::exists(two.book) && bytes(one.bank)==fixture);
    pick(1);
    assert(bytes(two.book)==mirror && bytes(two.bank)==state);
    std::cout<<"PASS shop, supplies, deposit, preference reload and read-only previews with mirror recovery.\n";

    checkpoint::State closed;
    closed.closedBook=true;
    closed.run.book={18,2,19};
    closed.account={8100,1<<bko::Stash};
    assert(closed.write(three.bank) && savefile::write(three.suit,"SUIT1 2\n"));
    assert(savefile::write(three.times,"7 4.5\n"));
    pick(2);
    assert(a.log.parts==18 && a.log.bestStage==19 && a.game.run.scrap==5 && a.game.run.hearts==4);
    assert(!a.hud.hasSave && a.scores.at(7)==4.5f && a.world.suitDesign==2);
    key(SDLK_RETURN);
    assert(a.mode==Mode::Running && a.game.run.perks==1<<bko::Stash);
    home();
    key(SDLK_j); key(SDLK_3);key(SDLK_RETURN);
    assert(s.confirm && s.index==2);
    const auto before=bytes(three.bank);
    const auto oldRevision=a.savedRun.revision;
    {
        savefile::ProfileLock writer(three.bank);
        assert(writer);
        key(SDLK_y);
        assert(!s.confirm && s.open && !s.error.empty() && bytes(three.bank)==before);
        shot("busy");
    }
    key(SDLK_3);key(SDLK_RETURN);key(SDLK_y);
    assert(!s.open && a.mode==Mode::Running && a.savedRun.revision==oldRevision+1);
    assert(a.game.run.stage==1 && a.log.parts==18 && a.account.balance==8100 &&
           a.account.has(bko::Stash) && a.world.suitDesign==2 && a.game.run.scrap==5);
    assert(bytes(one.bank)==fixture && bytes(two.bank)==state);
    home();pick(0);
    assert(a.scores.at(7)==12.5f && a.world.suitDesign==0 && !a.account.upgrades);
    std::cout<<"PASS independent suit, bank, perks, parts and times. Lock refusal preserved the old launch.\n";

    // A second game's commit between showing the warning and pressing Y.
    key(SDLK_j);key(SDLK_2);key(SDLK_RETURN);
    assert(s.index==1 && s.confirm);
    checkpoint::State other;
    assert(other.read(two.bank)); other.account.balance+=19;
    assert(other.write(two.bank));
    key(SDLK_y);
    assert(s.open && !s.confirm && !s.error.empty() && s.current==0 && a.account.balance==418);
    assert(bytes(two.bank)==other.encode() && bytes(one.bank)==fixture);
    // Two offline copies take different transactions from one base.
    auto divergent=other;
    ++divergent.account.balance;
    assert(savefile::write(two.bank,divergent.encode()));
    auto stale=other;
    assert(!stale.write(two.bank) && bytes(two.bank)==divergent.encode());
    key(SDLK_2); key(SDLK_RETURN);
    assert(s.confirm);
    key(SDLK_y);
    assert(!s.confirm && s.open && !s.error.empty() && bytes(two.bank)==divergent.encode());
    assert(savefile::write(two.bank,other.encode()));
    std::cout<<"PASS two divergent banks at the same revision, stale write and stale replacement refused.\n";
    key(SDLK_ESCAPE);
    assert(savefile::write(a.slotMarker,campaignSave::marker(2)));
    key(SDLK_c);
    assert(a.game.run.stage==3 && s.current==0 && a.account.balance==418);
    a.saveCheckpoint();
    assert(a.savedRun.revision==88 && a.savedRun.run.tender==0xf3456578u && bytes(two.bank)==other.encode());
    home();
    auto migrated=bytes(one.bank);
    boot(); assert(s.current==2 && a.account.balance==8100);
    assert(savefile::write(two.bank,"SLIP-BKO 999\n"));
    key(SDLK_l); key(SDLK_2); key(SDLK_RETURN);
    assert(s.open && s.rows[1].damaged && s.current==2 && !s.confirm);
    key(SDLK_ESCAPE);
    key(SDLK_j);key(SDLK_2);key(SDLK_y);
    assert(!s.confirm && s.open && !s.error.empty());
    shot("protected");
    a.act(SlotGuest);
    assert(a.hud.console.practice && a.mode==Mode::Running && a.checkpointFile.empty());
    a.saveCheckpoint();
    home();
    assert(!a.hud.console.practice && bytes(two.bank)=="SLIP-BKO 999\n" && bytes(one.bank)==migrated);
    assert(savefile::write(two.bank,other.encode()));
    assert(savefile::write(a.slotMarker,"SLOT1 0\n"));
    boot(); assert(!a.hud.hasSave && a.hud.saveFailed && a.invalidMarker);
    key(SDLK_RETURN);assert(s.open && a.mode==Mode::Menu); key(SDLK_ESCAPE);
    pick(0);assert(bytes(a.slotMarker)=="SLOT1 1\n" && a.hud.hasSave);
    std::cout<<"PASS stale confirmation, external slot switch, lazy migration, unreadable slot, guest, marker repair.\n";

    const auto finger=[&](Action action) {
        auto &nav=a.hud.controller;
        nav.attached=true; a.frame(); nav.attached=false;
        for(auto t:nav.targets) if(t.id==action) {
            for(auto type:{SDL_FINGERDOWN,SDL_FINGERUP}) {
                SDL_Event e{}; e.type=type;
                e.tfinger.fingerId=3; e.tfinger.x=t.center.x; e.tfinger.y=t.center.y;
                assert(a.touchEvent(e));
            }
            return;
        }
        std::cerr<<"No target "<<int(action)<<"\n";
        assert(false);
    };
    for(auto size:{vec2(390,844),vec2(720,1280),vec2(800,840),vec2(960,720),vec2(1280,800)}) {
        SDL_SetWindowSize(a.window,int(size.x),int(size.y));
        a.hud.pad.enabled=true;
        finger(SlotOpen);assert(s.open && !s.launch);
        finger(SlotLast);finger(SlotChoose);
        assert(!s.open && s.current==2);
        finger(Play);finger(SlotFirst);finger(SlotChoose);
        assert(s.confirm && s.index==0);
        finger(SlotBack);finger(SlotBack);
        assert(!s.open && bytes(one.bank)==migrated);
        finger(SlotOpen);finger(SlotFirst);
        shot("picker-"+std::to_string(int(size.x)));
        finger(SlotChoose);
        assert(!s.open && s.current==0 && a.account.balance==418);
    }
    std::cout<<"PASS five touch layouts including narrow portrait, Deck aspect and repeated safe cancellation.\n";
    a.hud.pad.enabled=false;
    a.startPad();
    VirtualPad pad{a};
    pad.attach();pad.tick();a.frame();
    pad.go(SlotOpen);assert(s.open && !s.launch);
    pad.tap(C::Down);pad.tap(C::A);
    assert(!s.open && s.current==1);
    pad.go(Play);assert(s.open && s.launch);
    pad.tap(C::A);assert(s.confirm && s.index==1);
    a.frame();
    for(auto t:a.hud.controller.targets) if(t.id==SlotReplace) pad.point(t.center);
    a.frame();
    assert(a.hud.hot==SlotReplace);
    pad.tap(C::A);
    assert(!s.confirm && s.open && bytes(two.bank)==other.encode());
    pad.tap(C::A); assert(s.confirm);
    pad.tap(C::Y);
    assert(!s.open && a.mode==Mode::Running && a.account.balance==144 && s.current==1);
    assert(a.savedRun.revision==other.revision+1 && bytes(one.bank)==migrated);
    pad.remove();
    std::cout<<"PASS controller pointer, D-pad, A cancels even over Replace, Y confirms once.\n";
}
