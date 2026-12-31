package pl.aridlin.blacksun;

import org.libsdl.app.SDLActivity;

public final class FlightActivity extends SDLActivity {
    // A native session owns its process-wide GL meshes. Once SDL has joined
    // its thread and shut down, dispose of that process too. Home and normal
    // pause/resume keep the same activity, context and game running.
    @Override protected void onDestroy() {
        super.onDestroy();
        if (isFinishing() && !isChangingConfigurations()) System.exit(0);
    }

    @Override protected String[] getLibraries() {
        return new String[] {"SDL2", "slipstream"};
    }

    @Override protected String[] getArguments() {
        if (getIntent().getBooleanExtra("preview", false))
            return new String[] {"--story", "--black-sun", "--preview"};
        if (getIntent().getBooleanExtra("blackSun", false))
            return new String[] {"--story", "--black-sun"};
        return new String[] {"--story", "--menu"};
    }
}
