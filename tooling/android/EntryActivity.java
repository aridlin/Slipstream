package pl.aridlin.blacksun;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;

// An installer launch and a later launcher tap can carry different intents.
// Check the task before NativeActivity.onCreate touches the native window.
public final class EntryActivity extends Activity {
    @Override protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (isTaskRoot())
            startActivity(new Intent(this, StoryActivity.class));
        finish();
    }
}
