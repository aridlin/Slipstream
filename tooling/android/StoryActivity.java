package pl.aridlin.blacksun;

import android.content.Intent;

public final class StoryActivity extends RookfallActivity {
    @Override public String serviceAddress() { return ""; }

    // Invoked through JNI from the Rookfall event thread.
    public void startFlight(boolean blackSun, boolean preview) {
        runOnUiThread(() -> {
            if (isFinishing() || isDestroyed()) return;
            Intent flight = new Intent(this, FlightActivity.class);
            flight.putExtra("blackSun", blackSun);
            flight.putExtra("preview", preview);
            startActivity(flight);
        });
    }
}
