package pl.aridlin.slipstream;

import android.app.AlertDialog;
import android.content.Intent;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.widget.ProgressBar;
import android.widget.Toast;
import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.util.Arrays;
import java.util.Locale;
import org.libsdl.app.SDLActivity;

public final class SlipstreamActivity extends SDLActivity {
    private boolean checked;
    private Runnable pending;
    private Thread transfer;

    // A native session owns its process-wide GL meshes. Once SDL has joined
    // its thread and shut down, dispose of that process too. Home and normal
    // pause/resume keep the same activity, context and game running.
    @Override protected void onDestroy() {
        if (transfer != null) transfer.interrupt();
        super.onDestroy();
        if (isFinishing() && !isChangingConfigurations()) System.exit(0);
    }

    @Override protected String[] getLibraries() {
        return new String[] {"SDL2", "slipstream"};
    }

    @Override public void onWindowFocusChanged(boolean focused) {
        super.onWindowFocusChanged(focused);
        if (!focused || isFinishing() || isDestroyed()) return;
        if (!checked) {
            checked = true;
            new Thread(this::checkRelease, "Slipstream release check").start();
        }
        showWhenFocused();
    }

    // Never open the installer while the player is using another app.
    private void showWhenFocused() {
        if (pending == null || !hasWindowFocus() || isFinishing() || isDestroyed()) return;
        Runnable action = pending;
        pending = null;
        action.run();
    }

    private void checkRelease() {
        try {
            String installed = getPackageManager().getPackageInfo(getPackageName(), 0).versionName;
            byte[] key;
            try (InputStream in = getAssets().open("SlipstreamUpdate.der")) {
                key = UpdateFeed.readSmall(in);
            }
            UpdateFeed offer = UpdateFeed.latest(key);
            if (offer == null || !offer.newerThan(installed)) return;
            runOnUiThread(() -> {
                pending = () -> new AlertDialog.Builder(this)
                    .setTitle("Slipstream " + offer.version)
                    .setMessage(String.format(Locale.getDefault(),
                        "Download the %.1f MB update from GitHub?", offer.size / 1000000.0))
                    .setNegativeButton("Later", null)
                    .setPositiveButton("Download", (dialog, button) -> download(offer))
                    .show();
                showWhenFocused();
            });
        } catch (Exception offline) {
            // A failed check leaves the installed game playable offline.
        }
    }

    private void download(UpdateFeed offer) {
        ProgressBar bar = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        bar.setMax(100);
        int inset = (int)(24 * getResources().getDisplayMetrics().density);
        bar.setPadding(inset, inset, inset, inset);
        AlertDialog status = new AlertDialog.Builder(this)
            .setTitle("Downloading Slipstream " + offer.version)
            .setView(bar)
            .setNegativeButton("Cancel", (dialog, button) -> cancelDownload())
            .setOnCancelListener(dialog -> cancelDownload())
            .show();
        transfer = new Thread(() -> {
            boolean ready = false;
            File partial = new File(getCacheDir(), "Slipstream-download.apk");
            try {
                try (FileOutputStream stream = new FileOutputStream(partial)) {
                    offer.download(stream, percent -> runOnUiThread(() -> bar.setProgress(percent)));
                }
                checkPackage(partial, offer.version);
                ready = !Thread.currentThread().isInterrupted() && partial.renameTo(UpdateFile.apk(this));
            } catch (Exception unavailable) {
                // Incomplete or untrusted files stay outside the provider.
            } finally {
                if (!ready) partial.delete();
            }
            Thread worker = Thread.currentThread();
            boolean verified = ready;
            runOnUiThread(() -> {
                if (transfer != worker || isFinishing() || isDestroyed()) return;
                transfer = null;
                status.dismiss();
                pending = () -> {
                    if (verified) install(offer);
                    else new AlertDialog.Builder(this)
                        .setTitle("Update unavailable")
                        .setMessage("Couldn’t download and verify the update.")
                        .setNegativeButton("Later", null)
                        .setPositiveButton("Retry", (dialog, button) -> download(offer))
                        .show();
                };
                showWhenFocused();
            });
        }, "Slipstream download");
        transfer.start();
    }

    private void cancelDownload() {
        if (transfer != null) transfer.interrupt();
        transfer = null;
    }

    @SuppressWarnings("deprecation") // API 26 also needs the original signing identity.
    private void checkPackage(File file, String version) throws Exception {
        PackageManager manager = getPackageManager();
        PackageInfo installed = manager.getPackageInfo(getPackageName(), PackageManager.GET_SIGNATURES);
        PackageInfo candidate = manager.getPackageArchiveInfo(file.getPath(), PackageManager.GET_SIGNATURES);
        if (candidate == null || !getPackageName().equals(candidate.packageName)
                || !version.equals(candidate.versionName) || candidate.versionCode <= installed.versionCode
                || installed.signatures == null || installed.signatures.length == 0
                || !Arrays.equals(installed.signatures, candidate.signatures))
            throw new SecurityException("Unexpected application, version or signer");
    }

    private void install(UpdateFeed offer) {
        new AlertDialog.Builder(this)
            .setTitle("Slipstream " + offer.version + " is ready")
            .setMessage("Android will ask you to confirm installation.")
            .setNegativeButton("Later", null)
            .setPositiveButton("Open installer", (dialog, button) -> {
                Intent intent = new Intent(Intent.ACTION_VIEW);
                intent.setDataAndType(UpdateFile.URI, UpdateFile.MIME);
                intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
                try { startActivity(intent); }
                catch (RuntimeException unavailable) {
                    Toast.makeText(this, "Android couldn’t open the installer.", Toast.LENGTH_LONG).show();
                }
            })
            .show();
    }
}
