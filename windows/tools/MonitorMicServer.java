import android.media.AudioFormat;
import android.media.AudioRecord;
import android.media.MediaRecorder;
import android.os.SystemClock;
import java.io.FileDescriptor;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;

// Private stdin/stdout of one "adb shell -T" process. No listener, no files of audio.
// Only 'S' can open the mic. A heartbeat cannot start or restart a recording.
public final class MonitorMicServer {
    private static final Object lock = new Object();
    private static volatile long deadline;
    // Keep the request until acknowledged, even if X immediately follows S.
    private static boolean requested;
    private static long stopDeadline;
    private static final FileOutputStream out = new FileOutputStream(FileDescriptor.out);

    private static void control() {
        try {
            FileInputStream in = new FileInputStream(FileDescriptor.in);
            for (;;) {
                int c = in.read();
                synchronized (lock) {
                    long now = SystemClock.elapsedRealtime();
                    if (c == 'S' && deadline == 0 && stopDeadline == 0) {
                        requested = true;
                        deadline = now + 1100;
                    } else if (c == '+' && deadline > now) {
                        deadline = now + 1100;
                    } else if (c == 'X' && deadline != 0) {
                        stopDeadline = Math.min(deadline, now + 1100);
                        deadline = 0;
                    } else if (c != '+') break;
                    lock.notifyAll();
                }
            }
        } catch (IOException ignored) {
        } finally {
            System.exit(0);
        }
    }

    private static void watchdog() {
        // Stop even if the ADB link stalls while a read or write is blocked.
        for (;;) {
            synchronized (lock) {
                long expiry = deadline != 0 ? deadline : stopDeadline;
                long remaining = expiry - SystemClock.elapsedRealtime();
                if (expiry != 0 && remaining <= 0) System.exit(0);
                try { lock.wait(expiry == 0 ? 0 : remaining); }
                catch (InterruptedException e) { return; }
            }
        }
    }

    private static void record() throws IOException {
        int stereo = AudioFormat.CHANNEL_IN_STEREO;
        int pcm = AudioFormat.ENCODING_PCM_16BIT;
        int min = AudioRecord.getMinBufferSize(48000, stereo, pcm);
        if (min <= 0) throw new IOException("Unsupported capture format");
        AudioRecord mic = new AudioRecord(MediaRecorder.AudioSource.MIC, 48000, stereo, pcm,
                Math.max(16384, min * 2));
        try {
            if (deadline == 0) return;
            mic.startRecording();
            // The Windows adb shell client may expand LF to CRLF even with -T.
            // Base64.NO_WRAP preserves exact sample boundaries across versions.
            byte[] samples = new byte[1920]; // 10 ms of stereo PCM
            byte[] packet = new byte[4 + 2560];
            packet[0] = 'P'; packet[1] = 'C'; packet[2] = 'M'; packet[3] = '1';
            int offset = 0;
            while (deadline != 0) {
                int n = mic.read(samples, offset, samples.length - offset);
                if (n <= 0) throw new IOException("AudioRecord read failed");
                offset += n;
                if (offset == samples.length && deadline != 0) {
                    byte[] encoded = android.util.Base64.encode(samples, android.util.Base64.NO_WRAP);
                    System.arraycopy(encoded, 0, packet, 4, encoded.length);
                    out.write(packet);
                    offset = 0;
                }
            }
        } finally {
            mic.release();
        }
    }

    public static void main(String[] args) throws Exception {
        new Thread(MonitorMicServer::control, "MicControl").start();
        new Thread(MonitorMicServer::watchdog, "MicTimeout").start();
        try {
            out.write(new byte[]{'R', 'D', 'Y', '1'});
            for (;;) {
                synchronized (lock) {
                    while (!requested) lock.wait();
                    requested = false;
                }
                if (deadline != 0) record();
                synchronized (lock) {
                    stopDeadline = 0;
                    lock.notifyAll();
                }
                out.write(new byte[]{'E', 'N', 'D', '1'});
            }
        } finally {
            System.exit(0);
        }
    }
}
