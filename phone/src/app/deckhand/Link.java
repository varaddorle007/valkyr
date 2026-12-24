package app.deckhand;
import android.os.Handler; import android.os.Looper; import org.json.*; import java.io.*; import java.math.BigInteger; import java.net.*; import java.nio.ByteBuffer; import java.nio.charset.StandardCharsets; import java.security.*; import java.security.interfaces.ECPublicKey; import java.security.spec.*; import java.util.*; import java.util.concurrent.*; import javax.crypto.*; import javax.crypto.spec.*;

/** The connection to the PC. The phone waits, the PC comes to it; so Windows needs no firewall permission. Everything is encrypted. */
final class Link {
    static final int TCP = 47815, UDP = 47816;
    interface Face { void onState(); void onMessage(JSONObject m); void onBlob(String id, byte[] d); void onPairCode(String pc, String code); void onPairEnd(boolean ok); }
    private final Face face; private final Store store; private final Handler ui = new Handler(Looper.getMainLooper()); private final SecureRandom rnd = new SecureRandom();
    private volatile boolean run; private ServerSocket srv; private DatagramSocket udp; private volatile Session cur; private volatile CountDownLatch pairWait; private volatile boolean pairYes;
    volatile Screen screen; volatile boolean pairing; volatile String seen = ""; volatile long seenAt;
    Link(Store s, Face f) { store = s; face = f; }
    boolean up() { return cur != null; }
    void start() { if (run) return; run = true; new Thread(this::listen, "tcp").start(); new Thread(this::answer, "udp").start(); }
    void stop() { run = false; Session s = cur; if (s != null) s.bye(); close(srv); if (udp != null) udp.close(); CountDownLatch w = pairWait; if (w != null) w.countDown(); }
    void drop() { Session s = cur; if (s != null) s.bye(); }
    void confirm(boolean yes) { pairYes = yes; CountDownLatch w = pairWait; if (w != null) w.countDown(); }
    private static void close(Closeable c) { try { if (c != null) c.close(); } catch (IOException ignored) {} }

    // ---- "here I am": answers the PC's small call ----
    private void answer() {
        while (run) try (DatagramSocket s = new DatagramSocket(null)) {
            s.setReuseAddress(true); s.setBroadcast(true); s.bind(new InetSocketAddress(UDP)); udp = s; byte[] b = new byte[256];
            while (run) { DatagramPacket p = new DatagramPacket(b, b.length); s.receive(p); if (p.getLength() < 22 || !new String(b, 0, 4, StandardCharsets.ISO_8859_1).equals("DHB1") || store.on("off", false)) continue;
                byte[] pc = Arrays.copyOfRange(b, 4, 20); boolean pcPairs = b[20] == 1, known = store.pcKey(pc) != null; int n = Math.min(b[21] & 255, p.getLength() - 22); seen = new String(b, 22, n, StandardCharsets.UTF_8); seenAt = System.currentTimeMillis();
                if (cur != null || !(known || (pcPairs && pairing))) { if (cur == null) ui.post(face::onState); continue; }
                ByteBuffer o = ByteBuffer.allocate(23); o.put("DHR1".getBytes()).put(store.me).putShort((short) TCP).put((byte) (known ? 1 : 0)); s.send(new DatagramPacket(o.array(), 23, p.getSocketAddress())); }
        } catch (IOException e) { sleep(1000); }
    }
    private void listen() {
        while (run) try (ServerSocket s = new ServerSocket()) { s.setReuseAddress(true); s.bind(new InetSocketAddress(TCP), 4); srv = s; while (run) { Socket c = s.accept(); InetAddress a = c.getInetAddress(); if (busy.get() > 7 || !(a.isSiteLocalAddress() || a.isLinkLocalAddress() || a.isLoopbackAddress())) { close(c); continue; } busy.incrementAndGet(); new Thread(() -> { try { serve(c); } finally { busy.decrementAndGet(); } }, "pc").start(); } } catch (IOException e) { sleep(1000); }
    }
    volatile int every = 5000; volatile float rtt; private volatile long asked;       // how long the PC takes to answer
    private static void sleep(long ms) { try { Thread.sleep(ms); } catch (InterruptedException ignored) {} }

    private final java.util.concurrent.atomic.AtomicInteger busy = new java.util.concurrent.atomic.AtomicInteger(); volatile boolean old;
    private void serve(Socket c) {
        Session s = null; boolean wasPair = false;
        try { c.setTcpNoDelay(true); c.setSoTimeout(8000); DataInputStream in = new DataInputStream(new BufferedInputStream(c.getInputStream(), 16384)); OutputStream out = c.getOutputStream(); byte[] h = rd(in, 21); if (!new String(h, 0, 4, StandardCharsets.ISO_8859_1).equals("DHK1") || store.on("off", false)) return; byte[] pc = Arrays.copyOfRange(h, 5, 21); byte[] nb = new byte[16]; rnd.nextBytes(nb);
            if (h[4] == 1) { if (!pairing || pairWait != null) return; wasPair = true;
                byte[] com = rd(in, 32); String name = new String(rd(in, in.readUnsignedByte()), StandardCharsets.UTF_8); KeyPair kp = pair(); byte[] pb = point((ECPublicKey) kp.getPublic()), me = store.phoneName().getBytes(StandardCharsets.UTF_8); if (me.length > 60) me = Arrays.copyOf(me, 60);
                out.write(cat(pb, nb, new byte[]{(byte) me.length}, me)); out.flush(); byte[] pa = rd(in, 65), na = rd(in, 16); if (!MessageDigest.isEqual(com, sha(pa, na))) return;
                byte[] both = agree(kp, pa);
                byte[] t = cat(pa, pb, na, nb), d = sha(t, "code".getBytes()); long v = (ByteBuffer.wrap(d).getInt() & 0xFFFFFFFFL) % 1000000; String code = String.format(Locale.US, "%06d", v); byte[] key = hmac(sha(both), t, "key".getBytes());
                pairYes = false; CountDownLatch w = new CountDownLatch(1); pairWait = w; ui.post(() -> face.onPairCode(name, code)); s = new Session(c, in, out, key, na, nb); c.setSoTimeout(90000); s.frame(4096); if (!w.await(90, TimeUnit.SECONDS) || !pairYes) return;       // the PC's owner said yes, now the phone's
                store.savePc(pc, name, key); pairing = false; s.send("{\"t\":\"ok\"}"); s.name = name;
            } else { byte[] key = store.pcKey(pc); if (key == null) return; if (h[4] == 0) { this.old = true; ui.post(face::onState); return; } boolean pic = h[4] == 4; Screen v = screen; if (h[4] != 3 && !(pic && v != null)) return;
                byte[] na = rd(in, 16), pa = rd(in, 65); KeyPair kp = pair(); byte[] pb = point((ECPublicKey) kp.getPublic()); out.write(cat(nb, pb)); out.flush(); byte[] now = hmac(key, "now".getBytes(), sha(agree(kp, pa)), pa, pb);       // a fresh key for this connection only: whoever records it can't open it later, not even with the stored key
                s = new Session(c, in, out, now, pic ? cat("screen".getBytes(), na) : na, nb); s.frame(4096); s.send("{\"t\":\"ok\"}"); if (pic) { c.setSoTimeout(15000); v.run(s); return; }       // the picture of the PC screen, only when its owner asked for it here
                s.name = store.pcName(); this.old = false; }
            Session old = cur; if (old != null) old.bye(); c.setSoTimeout(15000); cur = s; if (wasPair) ui.post(() -> face.onPairEnd(true)); ui.post(face::onState); final Session me = s; new Thread(() -> { while (cur == me && run) { for (int i = 0; i < every && cur == me; i += 250) sleep(250); if (cur == me) { asked = System.nanoTime(); me.send("{\"t\":\"ping\"}"); } } }, "ping").start();
            while (run && cur == s) { byte[] f = s.frame(); if (f.length < 1) continue; if (f.length < 16 && asked != 0 && new String(f, StandardCharsets.UTF_8).contains("pong")) { rtt = Math.round((System.nanoTime() - asked) / 1e5) / 10f; asked = 0; continue; } if (f[0] == 'J') { JSONObject o = new JSONObject(new String(f, 1, f.length - 1, StandardCharsets.UTF_8)); ui.post(() -> { if (cur == me) face.onMessage(o); }); } else if (f[0] == 'B' && f.length >= 3) { int l = (f[1] & 255) << 8 | f[2] & 255; if (l + 3 > f.length) continue; String id = new String(f, 3, l, StandardCharsets.UTF_8); byte[] d = Arrays.copyOfRange(f, 3 + l, f.length); face.onBlob(id, d); } }
        } catch (Exception e) { android.util.Log.i("Valkyr", "link: " + e); } finally { close(c); if (wasPair) { pairWait = null; if (cur != s) ui.post(() -> face.onPairEnd(false)); } if (s != null && cur == s) { cur = null; ui.post(face::onState); } if (s != null) s.end(); }
    }
    void send(JSONObject o) { Session s = cur; if (s != null) s.send(o.toString()); }

    static final class Session {
        final Socket c; final DataInputStream in; final OutputStream out; final SecretKeySpec tk, rk; long tn, rn; String name = ""; final ExecutorService ex = Executors.newSingleThreadExecutor();
        Session(Socket c, DataInputStream in, OutputStream out, byte[] key, byte[] na, byte[] nb) throws Exception { this.c = c; this.in = in; this.out = out; rk = new SecretKeySpec(hmac(key, "pc".getBytes(), na, nb), "AES"); tk = new SecretKeySpec(hmac(key, "phone".getBytes(), na, nb), "AES"); }
        static GCMParameterSpec iv(long n) { return new GCMParameterSpec(128, ByteBuffer.allocate(12).putInt(0).putLong(n).array()); }
        void send(String s) { try { ex.execute(() -> { try { Cipher g = Cipher.getInstance("AES/GCM/NoPadding"); g.init(Cipher.ENCRYPT_MODE, tk, iv(tn++)); byte[] e = g.doFinal(("J" + s).getBytes(StandardCharsets.UTF_8)); out.write(ByteBuffer.allocate(4 + e.length).putInt(e.length).put(e).array()); out.flush(); } catch (Exception e) { close(c); } }); } catch (RejectedExecutionException ignored) {} }
        byte[] frame() throws Exception { return frame(8 << 20); }
        byte[] frame(int max) throws Exception { int n = in.readInt(); if (n < 16 || n > max) throw new IOException("size"); byte[] e = rd(in, n); Cipher g = Cipher.getInstance("AES/GCM/NoPadding"); g.init(Cipher.DECRYPT_MODE, rk, iv(rn++)); return g.doFinal(e); }
        void bye() { send("{\"t\":\"bye\"}"); try { ex.execute(() -> { sleep(60); close(c); }); } catch (RejectedExecutionException ignored) {} }
        void end() { ex.shutdown(); }
    }
    private static KeyPair pair() throws Exception { KeyPairGenerator g = KeyPairGenerator.getInstance("EC"); g.initialize(new ECGenParameterSpec("secp256r1")); return g.generateKeyPair(); }
    private static byte[] agree(KeyPair kp, byte[] q) throws Exception {
        ECParameterSpec ps = ((ECPublicKey) kp.getPublic()).getParams(); EllipticCurve e = ps.getCurve(); BigInteger m = ((ECFieldFp) e.getField()).getP(), x = new BigInteger(1, Arrays.copyOfRange(q, 1, 33)), y = new BigInteger(1, Arrays.copyOfRange(q, 33, 65)); if (q[0] != 4 || x.compareTo(m) >= 0 || y.compareTo(m) >= 0 || !y.multiply(y).mod(m).equals(x.multiply(x).add(e.getA()).multiply(x).add(e.getB()).mod(m))) throw new IOException("point");       // a made-up point could give the key away
        KeyAgreement ka = KeyAgreement.getInstance("ECDH"); ka.init(kp.getPrivate()); ka.doPhase(KeyFactory.getInstance("EC").generatePublic(new ECPublicKeySpec(new ECPoint(x, y), ps)), true); return ka.generateSecret();
    }
    static byte[] rd(DataInputStream i, int n) throws IOException { byte[] b = new byte[n]; i.readFully(b); return b; }
    static byte[] cat(byte[]... p) { int n = 0; for (byte[] b : p) n += b.length; ByteBuffer o = ByteBuffer.allocate(n); for (byte[] b : p) o.put(b); return o.array(); }
    static byte[] sha(byte[]... p) throws Exception { return MessageDigest.getInstance("SHA-256").digest(cat(p)); }
    static byte[] hmac(byte[] k, byte[]... p) throws Exception { Mac m = Mac.getInstance("HmacSHA256"); m.init(new SecretKeySpec(k, "HmacSHA256")); return m.doFinal(cat(p)); }
    private static byte[] point(ECPublicKey k) { byte[] o = new byte[65]; o[0] = 4; put(k.getW().getAffineX(), o, 1); put(k.getW().getAffineY(), o, 33); return o; }
    private static void put(BigInteger v, byte[] o, int at) { byte[] b = v.toByteArray(); int n = Math.min(32, b.length); System.arraycopy(b, b.length - n, o, at + 32 - n, n); }
}
