package pl.aridlin.rookfall;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;

// Keep the published launcher alias and the original NativeActivity. A
// second launcher tap brings the existing task back without recreating EGL.
public final class EntryActivity extends Activity {
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (isTaskRoot()) {
            Intent game = new Intent(this, RookfallActivity.class);
            String server = getIntent().getStringExtra("rookfall_server");
            if (server != null) game.putExtra("rookfall_server", server);
            startActivity(game);
        }
        finish();
    }
}
