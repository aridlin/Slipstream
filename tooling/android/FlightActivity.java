package pl.aridlin.blacksun;

import org.libsdl.app.SDLActivity;

public final class FlightActivity extends SDLActivity {
    @Override protected String[] getLibraries() {
        return new String[] {"SDL2", "slipstream"};
    }

    @Override protected String[] getArguments() {
        if (getIntent().getBooleanExtra("preview", false))
            return new String[] {"--story", "--black-sun", "--preview"};
        if (getIntent().getBooleanExtra("blackSun", false))
            return new String[] {"--story", "--black-sun"};
        return new String[] {"--story"};
    }
}
