package pl.aridlin.slipstream;

import org.libsdl.app.SDLActivity;

public final class SlipstreamActivity extends SDLActivity {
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
}
