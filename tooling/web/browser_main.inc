#include <emscripten/html5.h>

// Drive the same simulation from the browser's compositor. The game must
// outlive main(), so callbacks never reference an unwound stack frame.
namespace {
struct Browser {
    App app;
    double previous = 0, deadline=0;
};
void reportError(const char *error) {
    std::cerr << "Slipstream: " << error << "\n";
    EM_ASM({Module['showError'](UTF8ToString($0));}, error);
}
EM_BOOL drawFrame(double now, void *data) {
    auto &browser = *static_cast<Browser *>(data);
    auto &game = browser.app;
    float delta = browser.previous ? float((now - browser.previous) / 1000.) : 0;
    if(int limit=game.frameLimit()) {
        if (browser.deadline>now+.5 && browser.deadline<now+40.)return EM_TRUE;
        browser.deadline=std::max(browser.deadline,now-1000./limit)+1000./limit;
        if(browser.deadline<=now)browser.deadline=now+1000./limit;
    }else browser.deadline=0;
    browser.previous = now;
    try {
        double cssW = 0, cssH = 0;
        if (emscripten_get_element_css_size("#canvas", &cssW, &cssH) == EMSCRIPTEN_RESULT_SUCCESS &&
            cssW > 0 && cssH > 0) {
            int w, h;
            SDL_GetWindowSize(game.window, &w, &h);
            // Bound fill rate on phones while retaining a real portrait buffer.
            const double scale = std::min({emscripten_get_device_pixel_ratio(), 2160. / std::max(cssW, cssH),
                                           std::sqrt(2359296. / (cssW * cssH))});
            const int x = std::max(1, int(std::round(cssW * scale)));
            const int y = std::max(1, int(std::round(cssH * scale)));
            if (w != x || h != y)
                SDL_SetWindowSize(game.window, x, y);
        }
        // The text field is independent of the canvas. Only a submitted
        // value is passed to the existing size-limited flight decoder.
        if (game.hud.trial.open) {
            int length = EM_ASM_INT({
                const text = Module['pendingFlight'];
                if (typeof text !== 'string') return -1;
                if (text.length > 0 && text.length <= $0 && lengthBytesUTF8(text) == text.length) return text.length;
                delete Module['pendingFlight'];
                return 0;
            }, int(FlightCard::maxText));
            if (length >= 0) {
                std::string code(size_t(length), ' ');
                if (length) EM_ASM({
                    stringToUTF8(Module['pendingFlight'], $0, $1);
                    delete Module['pendingFlight'];
                }, code.data(), length + 1);
                game.trialRead(code);
            }
        }
        game.events();
        if (!game.running) {
            SDL_Quit();
            EM_ASM({Module['leave']();});
            return EM_FALSE;
        }
        game.advance(std::clamp(delta, 0.f, .1f));
        game.frame();
        EM_ASM({
            const canvas = Module['canvas'];
            canvas.dataset.phase = $6 ? ($7 ? 'choice' : $8 ? 'simulation' : 'briefing') :
                $0 ? 'room' : $1 ? 'opening' : $2 ? 'ending' :
                $3 ? ($9 ? 'drill' : 'flight') : $4 ? 'menu' : 'hold';
            document.getElementById('wait').hidden = true;
            Module['titleFrame'](canvas.dataset.phase === 'menu' && !!$5);
        }, game.world.room >= 0, game.world.opening >= 0, game.world.ending >= 0,
            game.mode == Mode::Running, game.mode == Mode::Menu,
            !game.hud.settings.open && !game.hud.planner.open &&
            !game.hud.trial.open && !game.hud.reel.open &&
            !game.hud.slots.open && !game.hud.school.open && !game.hud.wardrobe.open &&
            !game.hud.console.open && !game.hud.atm.open &&
            !game.hud.wires.open && !game.hud.room.active() && game.hud.command.empty(),
            game.hud.offer.active(), game.hud.offer.choice(), game.hud.offer.inRoom(), game.hud.school.mission);
        return EM_TRUE;
    } catch (const std::exception &e) {
        reportError(e.what());
        return EM_FALSE;
    }
}
} // namespace

int main(int argc, char **argv) {
    EM_ASM({ Module['audioCredits'] = function() { return UTF8ToString($0); }; }, slipstreamAudioCredits());
    static Browser browser;
    auto &game = browser.app;
    try {
        bool story = false, reveal = false, menu = false;
        for (int i = 1; i < argc; ++i) {
            std::string arg(argv[i]);
            if (arg == "--menu")
                menu = true;
            if (arg == "--story")
                story = true;
            if (arg == "--black-sun")
                story = reveal = true;
            if (arg == "--preview")
                game.preview = true;
        }
        game.init(game.seeds(), 1, false, story);
        const bool freshReveal = reveal && !game.hud.hasSave;
        if (story && (!menu || reveal)) {
            game.act(game.hud.hasSave ? ContinueRun : Play);
            game.entryWipe = .45f;
        }
        if (reveal && game.mode!=Mode::Menu)
            game.blackSun(freshReveal);
        emscripten_request_animation_frame_loop(drawFrame, &browser);
        return 0;
    } catch (const std::exception &e) {
        reportError(e.what());
        return 1;
    }
}
