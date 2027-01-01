#pragma once
#include "checkpoint.hpp"
#include "slots.hpp"

namespace campaignSave {
// Slot one is the existing profile, in place. Keep auxiliary records beside
// the checkpoint so every platform can use its existing storage directory.
inline std::string file(const std::string &dir, int index, const char *stem, const char *ext=".txt") {
    return savefile::utf8(savefile::path(dir) / (std::string(stem) +
        (index ? "-" + std::to_string(index+1) : "") + ext));
}
inline bool refresh(const std::string &name) {
#ifdef __EMSCRIPTEN__
    return browserRestore(name.c_str());
#else
    (void)name;
    return true;
#endif
}
inline std::string marker(int i) { return "SLOT1 " + std::to_string(i + 1) + "\n"; }

inline int preference(const std::string &path) {
    if (!refresh(path)) return -1;
    std::error_code ec;
    if (!std::filesystem::exists(savefile::path(path),ec)) return ec ? -1 : 0;
    std::ifstream in(savefile::path(path), std::ios::binary);
    char bytes[16];
    if (!in || in.read(bytes,sizeof bytes) || !in.eof() || in.bad()) return -1;
    for (int i=0;i<3;i++)
        if (std::string_view(bytes,in.gcount()) == marker(i)) return i;
    return -1;
}

struct Files {
    std::string bank, book, times, suit;
    Files(const std::string &dir, int i)
        : bank(file(dir,i,"bko-v1",".save")), book(file(dir,i,"beacon-v1")),
          times(file(dir,i,"times-30")), suit(file(dir,i,"suit-v1")) {}
    bool refreshAll() const {
        return refresh(bank) && refresh(book) && refresh(times) && refresh(suit);
    }
};
inline bool newer(const Logbook &a,const Logbook &b) {
    return a.parts>b.parts || a.bestStage>b.bestStage || a.convoys>b.convoys;
}
inline bool readBook(const std::string &name, Logbook &out) {
    Logbook b;
    std::ifstream input(savefile::path(name));
    if (!(input>>b.parts>>b.convoys>>b.bestStage) || b.parts<0 || b.parts>beaconParts ||
        b.bestStage<0 || b.bestStage>stages || b.convoys<0 || b.convoys>=1000000000) return false;
    input>>std::ws;
    if(!input.eof() || input.bad()) return false;
    out=b;
    return true;
}

// Browsing may inspect another slot, but must never promote its beacon,
// settle its shop, update its timestamps or change the current profile.
struct Snapshot {
    checkpoint::State state;
    Logbook book{};
    CampaignSlots::Info info;
    bool mirrorBehind=false;
    std::string stamp;
    void read(const Files &paths, bool peaceful) {
        info.damaged=true;
        if(!paths.refreshAll()) return;
        std::error_code ec;
        for(const auto *name:{&paths.bank,&paths.book,&paths.times,&paths.suit}) {
            bool exists=std::filesystem::exists(savefile::path(*name),ec);
            if(ec) return;
            if(!exists) continue;
            if(!std::filesystem::is_regular_file(savefile::path(*name),ec) || ec) return;
            info.used=true;
            if(name==&paths.bank && (!state.read(*name,peaceful) || state.unreadable)) return;
            if(name==&paths.book && !readBook(*name,book)) return;
        }
        // An older delivery cannot be resumed after a higher beacon was
        // committed. A committed bank can also repair a lagging mirror.
        if(state.active || state.closedBook) {
            const auto &b=state.run.book;
            if(!newer(book,b)) {
                mirrorBehind=newer(b,book);
                book=b;
                info.active=state.active;
            }
        }
        info.damaged=false;
        info.stage=state.run.stage;
        info.aboard=state.aboard;
        info.difficulty=state.difficulty;
        info.balance=state.account.balance;
        info.parts=book.parts;
        info.convoys=book.convoys;
        info.best=book.bestStage;
        stamp=state.sourceBytes+" "+std::to_string(book.parts)+" "+std::to_string(book.convoys)+
              " "+std::to_string(book.bestStage);
    }
};
} // namespace campaignSave
