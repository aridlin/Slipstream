package pl.aridlin.slipstream;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.InterruptedIOException;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.security.KeyFactory;
import java.security.MessageDigest;
import java.security.Signature;
import java.security.spec.X509EncodedKeySpec;
import java.util.HashSet;
import java.util.Set;

// A signed release manifest selects an APK by name. URLs never come from the feed.
final class UpdateFeed {
    static final String RELEASES = "https://github.com/aridlin/Slipstream/releases/";
    static final String FILE = "Slipstream-Android.apk";
    private static final String VERSION = "[0-9]{1,4}(\\.[0-9]{1,4}){2}";
    private static final int CAP = 32 * 1024 * 1024;
    final String version;
    final int size;
    final byte[] digest;

    private UpdateFeed(String version, int size, String hash) {
        this.version = version;
        this.size = size;
        digest = new byte[32];
        for (int i = 0; i < digest.length; ++i)
            digest[i] = (byte)Integer.parseInt(hash.substring(i*2, i*2+2), 16);
    }

    static UpdateFeed parse(byte[] packet, byte[] publicKey) throws Exception {
        final int signed = packet.length - 384;
        if (signed <= 0 || packet.length > 4096) return null;
        Signature verifier = Signature.getInstance("SHA256withRSA");
        verifier.initVerify(KeyFactory.getInstance("RSA").generatePublic(new X509EncodedKeySpec(publicKey)));
        verifier.update(packet, 0, signed);
        if (!verifier.verify(packet, signed, 384)) return null;
        String[] parts = new String(packet, 0, signed, StandardCharsets.US_ASCII).split("\\s+");
        if (parts.length < 6 || parts.length % 3 != 0 || !parts[0].equals("SLIPSTREAM-UPDATE-1")
                || !parts[1].matches(VERSION) || !parts[2].matches("native-[0-9a-f]{12}")) return null;
        UpdateFeed offer = null;
        Set<String> seen = new HashSet<>();
        for (int i = 3; i < parts.length; i += 3) {
            String name = parts[i], bytes = parts[i+1], hash = parts[i+2];
            if (!seen.add(name) || !bytes.matches("[1-9][0-9]{0,9}") || !hash.matches("[0-9a-f]{64}"))
                return null;
            if (name.equals(FILE)) {
                long n = Long.parseLong(bytes);
                if (n > CAP) return null;
                offer = new UpdateFeed(parts[1], (int)n, hash);
            }
        }
        return offer;
    }

    boolean newerThan(String installed) {
        if (installed == null || !installed.matches(VERSION)) return false;
        String[] a = version.split("\\."), b = installed.split("\\.");
        for (int i = 0; i < 3; i++) {
            int delta = Integer.parseInt(a[i]) - Integer.parseInt(b[i]);
            if (delta != 0) return delta > 0;
        }
        return false;
    }

    String downloadURL() { return RELEASES + "download/v" + version + "/" + FILE; }

    private static HttpURLConnection open(String url) throws IOException {
        URL target = new URL(url);
        for (int i = 0; i <= 5; ++i) {
            String site = target.getHost();
            if (!target.getProtocol().equals("https") || target.getUserInfo() != null
                    || (target.getPort() != -1 && target.getPort() != 443)
                    || !(site.equals("github.com") || site.equals("release-assets.githubusercontent.com")
                    || site.equals("objects.githubusercontent.com") || site.equals("github-releases.githubusercontent.com")))
                throw new IOException("Unexpected release host");
            HttpURLConnection c = (HttpURLConnection)target.openConnection();
            c.setInstanceFollowRedirects(false);
            c.setUseCaches(false);
            c.setConnectTimeout(5000);
            c.setReadTimeout(10000);
            c.setRequestProperty("Accept-Encoding", "identity");
            c.setRequestProperty("Cache-Control", "no-cache");
            try {
                int status = c.getResponseCode();
                if (status == 200) return c;
                String next = c.getHeaderField("Location");
                if (status < 300 || status >= 400 || next == null)
                    throw new IOException("Release unavailable");
                target = new URL(target, next);
            } catch (IOException error) {
                c.disconnect();
                throw error;
            }
            c.disconnect();
        }
        throw new IOException("Too many redirects");
    }

    static byte[] readSmall(InputStream in) throws IOException {
        byte[] chunk = new byte[1024];
        ByteArrayOutputStream data = new ByteArrayOutputStream();
        for (int n; (n = in.read(chunk)) != -1;) {
            if (data.size() + n > 4096) throw new IOException("Oversized metadata");
            data.write(chunk, 0, n);
        }
        return data.toByteArray();
    }

    static UpdateFeed latest(byte[] key) throws Exception {
        HttpURLConnection c = open(RELEASES + "latest/download/update-v1.bin");
        try (InputStream in = c.getInputStream()) {
            return parse(readSmall(in), key);
        } finally {
            c.disconnect();
        }
    }

    interface Progress { void percent(int value); }

    void copyVerified(InputStream in, OutputStream out, Progress progress) throws Exception {
        byte[] chunk = new byte[32768];
        MessageDigest sha = MessageDigest.getInstance("SHA-256");
        int total = 0, previous = -1;
        for (int n; (n = in.read(chunk)) != -1;) {
            if (Thread.currentThread().isInterrupted()) throw new InterruptedIOException();
            total += n;
            if (total > size) throw new IOException("APK larger than expected");
            sha.update(chunk, 0, n);
            out.write(chunk, 0, n);
            int current = (int)(100L * total / size);
            if (current != previous) progress.percent(current);
            previous = current;
        }
        if (total != size || !MessageDigest.isEqual(digest, sha.digest()))
            throw new IOException("APK did not match the signed release");
    }

    void download(OutputStream out, Progress progress) throws Exception {
        HttpURLConnection c = open(downloadURL());
        try (InputStream in = c.getInputStream()) {
            copyVerified(in, out, progress);
        } finally {
            c.disconnect();
        }
    }
}
