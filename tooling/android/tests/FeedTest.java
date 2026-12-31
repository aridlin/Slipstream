package pl.aridlin.slipstream;

import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.Paths;
import java.security.KeyPair;
import java.security.KeyPairGenerator;
import java.security.MessageDigest;
import java.security.Signature;

// Run on a local JVM. The fixture identity exists only in memory.
public final class FeedTest {
    private static void require(boolean value) {
        if (!value) throw new AssertionError();
    }

    private static byte[] encode(String text, KeyPair pair) throws Exception {
        byte[] bytes = text.getBytes(StandardCharsets.US_ASCII);
        Signature signer = Signature.getInstance("SHA256withRSA");
        signer.initSign(pair.getPrivate());
        signer.update(bytes);
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        out.write(bytes);
        out.write(signer.sign());
        return out.toByteArray();
    }

    private static String hash(byte[] bytes) throws Exception {
        StringBuilder text = new StringBuilder();
        for (byte b : MessageDigest.getInstance("SHA-256").digest(bytes))
            text.append(String.format("%02x", b & 255));
        return text.toString();
    }

    private static boolean accepts(UpdateFeed offer, byte[] bytes) throws Exception {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        int[] last = {0};
        try {
            offer.copyVerified(new ByteArrayInputStream(bytes), out, n -> {
                require(n >= last[0] && n <= 100);
                last[0] = n;
            });
            return last[0] == 100 && out.size() == offer.size;
        } catch (IOException rejected) {
            return false;
        }
    }

    public static void main(String[] args) throws Exception {
        if (args.length == 3) {
            UpdateFeed actual = UpdateFeed.parse(Files.readAllBytes(Paths.get(args[0])),
                    Files.readAllBytes(Paths.get(args[1])));
            require(actual != null && accepts(actual, Files.readAllBytes(Paths.get(args[2]))));
            System.out.println("Verified signed release " + actual.version + " / " + actual.size + " bytes");
            return;
        }
        KeyPairGenerator generator = KeyPairGenerator.getInstance("RSA");
        generator.initialize(3072);
        KeyPair pair = generator.generateKeyPair();
        byte[] key = pair.getPublic().getEncoded();
        byte[] payload = new byte[131071];
        String row = " " + payload.length + " " + hash(payload) + "\n";
        String prefix = "SLIPSTREAM-UPDATE-1\n0.4.10\nnative-1a2b3c4d5e6f\n" +
                "Slipstream-Linux-x64" + row + "Slipstream-Windows-x64.exe" + row;
        String body = prefix + UpdateFeed.FILE + row;
        byte[] packet = encode(body, pair);
        UpdateFeed offer = UpdateFeed.parse(packet, key);
        require(offer != null && offer.newerThan("0.4.2") && !offer.newerThan("0.4.10")
                && !offer.newerThan("0.5.0") && !offer.newerThan(null));
        require(offer.downloadURL().equals(
                "https://github.com/aridlin/Slipstream/releases/download/v0.4.10/Slipstream-Android.apk"));
        require(accepts(offer, payload));
        require(!accepts(offer, new byte[1]) && !accepts(offer, new byte[payload.length + 1]));
        payload[9]++;
        require(!accepts(offer, payload));
        packet[10]++;
        require(UpdateFeed.parse(packet, key) == null);
        for (String invalid : new String[]{prefix, body + UpdateFeed.FILE + row,
                body.replace("SLIPSTREAM-UPDATE-1", "OTHER-UPDATE-1"),
                body.replace("0.4.10", "0.5"), body.replace("native-", "edition-"),
                body.replace("131071", "33554433")})
            require(UpdateFeed.parse(encode(invalid, pair), key) == null);
        require(UpdateFeed.parse(new byte[4097], key) == null);
        System.out.println("Release signature, platform, version, byte count and hash checks passed");
    }
}
