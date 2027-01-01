package pl.aridlin.network;

import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.util.Arrays;

/** Called only by the game's network worker, shared by both Android editions. */
public final class RoomTransport {
    private RoomTransport() {}

    // Prefix the raw response bytes with the two-byte HTTP status code.
    public static byte[] post(byte[] body) {
        HttpURLConnection conn = null;
        try {
            conn = (HttpURLConnection) new URL("https://aridlin.pl/slipstream/rooms/").openConnection();
            conn.setInstanceFollowRedirects(false);
            conn.setUseCaches(false);
            conn.setConnectTimeout(1500);
            conn.setReadTimeout(2200);
            conn.setDoOutput(true);
            conn.setRequestMethod("POST");
            conn.setRequestProperty("Content-Type", "text/plain");
            conn.setFixedLengthStreamingMode(body.length);
            try (OutputStream out = conn.getOutputStream()) {
                out.write(body);
            }
            int status = conn.getResponseCode();
            if (status < 100) throw new IOException();
            byte[] data = new byte[2 + 4096 + 1];
            data[0] = (byte) (status >> 8);
            data[1] = (byte) status;
            int length = 2;
            try (InputStream in = status >= 400 ? conn.getErrorStream() : conn.getInputStream()) {
                if (in != null) {
                    int count;
                    while ((count = in.read(data, length, data.length - length)) != -1) {
                        length += count;
                        if (length == data.length) throw new IOException();
                    }
                }
            }
            // A fully consumed, closed response lets Android reuse the connection.
            return Arrays.copyOf(data, length);
        } catch (IOException | RuntimeException e) {
            if (conn != null) conn.disconnect();
            return null;
        }
    }
}
