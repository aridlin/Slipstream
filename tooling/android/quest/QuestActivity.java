package pl.aridlin.slipstream.quest;
import org.libsdl.app.SDLActivity;

public final class QuestActivity extends SDLActivity {
    @Override protected String[] getLibraries() {
        return new String[]{"SDL2","openxr_loader","slipstream"};
    }
    @Override protected void onDestroy() {
        super.onDestroy();
        if (isFinishing() && !isChangingConfigurations()) System.exit(0);
    }
}
