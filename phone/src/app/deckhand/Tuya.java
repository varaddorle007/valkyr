package app.deckhand;
import org.json.*; import java.io.*; import java.net.*; import java.nio.ByteBuffer; import java.nio.charset.StandardCharsets; import java.security.*; import java.util.*; import java.util.zip.CRC32; import javax.crypto.*; import javax.crypto.spec.*;

/** Smart Life / Tuya lamps and plugs on the own Wi-Fi, versions 3.3, 3.4 and 3.5. The lamp's own "local key" is needed. Layout of the messages: as documented by the TinyTuya project. */
final class Tuya {
    private static final int START = 3, RESP = 4, FINISH = 5, CONTROL = 7, QUERY = 10, CONTROL2 = 13, QUERY2 = 16; private final String ip, id, ver; private final byte[] real; private byte[] ses; private Socket s; private DataInputStream in; private int seq = 1; private char type = '?'; private int gangs = 1; private boolean seen; private final boolean plug;
    Tuya(String ip, String id, String key, String ver, boolean plug) { this.plug = plug; this.ip = ip; this.id = id; this.real = key.getBytes(StandardCharsets.UTF_8); this.ver = ver.isEmpty() ? "3.3" : ver; ses = real; }

    static byte[] ecb(byte[] k, byte[] d, boolean enc, boolean pad) throws GeneralSecurityException { Cipher c = Cipher.getInstance(pad ? "AES/ECB/PKCS5Padding" : "AES/ECB/NoPadding"); c.init(enc ? Cipher.ENCRYPT_MODE : Cipher.DECRYPT_MODE, new SecretKeySpec(k, "AES")); return c.doFinal(d); }
    static byte[] gcm(byte[] k, byte[] iv, byte[] aad, byte[] d, boolean enc) throws GeneralSecurityException { Cipher c = Cipher.getInstance("AES/GCM/NoPadding"); c.init(enc ? Cipher.ENCRYPT_MODE : Cipher.DECRYPT_MODE, new SecretKeySpec(k, "AES"), new GCMParameterSpec(128, iv)); if (aad != null) c.updateAAD(aad); return c.doFinal(d); }
    static byte[] mac(byte[] k, byte[] d) throws GeneralSecurityException { Mac m = Mac.getInstance("HmacSHA256"); m.init(new SecretKeySpec(k, "HmacSHA256")); return m.doFinal(d); }
    private static byte[] rnd(int n) { byte[] b = new byte[n]; new SecureRandom().nextBytes(b); return b; }
    private static byte[] cat(byte[]... p) { ByteArrayOutputStream o = new ByteArrayOutputStream(); for (byte[] x : p) o.write(x, 0, x.length); return o.toByteArray(); }

    /** One message, sealed the way this version wants it. */
    static byte[] frame(String ver, int seq, int cmd, byte[] plain, byte[] key) throws GeneralSecurityException {
        boolean bare = cmd <= FINISH || cmd == QUERY || cmd == QUERY2 || cmd == 0x25; byte[] head = bare ? new byte[0] : Arrays.copyOf(ver.getBytes(), 15);
        if (ver.equals("3.5")) { byte[] iv = rnd(12), p = cat(head, plain), h = ByteBuffer.allocate(18).putInt(0x6699).putShort((short) 0).putInt(seq).putInt(cmd).putInt(12 + p.length + 16).array(); return cat(h, iv, gcm(key, iv, Arrays.copyOfRange(h, 4, 18), p, true), new byte[]{0, 0, (byte) 0x99, 0x66}); }
        boolean four = ver.equals("3.4"); byte[] body = four ? ecb(key, cat(head, plain), true, true) : cat(head, ecb(key, plain, true, true)), m = ByteBuffer.allocate(16 + body.length).putInt(0x55AA).putInt(seq).putInt(cmd).putInt(body.length + (four ? 36 : 8)).put(body).array(), t; if (four) t = mac(key, m); else { CRC32 c = new CRC32(); c.update(m); t = ByteBuffer.allocate(4).putInt((int) c.getValue()).array(); } return cat(m, t, new byte[]{0, 0, (byte) 0xAA, 0x55});
    }
    /** Reads one message. Returns the opened content; what = the command it carries. */
    static byte[] open(DataInputStream in, byte[] key, boolean four, int[] what) throws IOException, GeneralSecurityException {
        int p = in.readInt(); if (p == 0x6699) { byte[] h = new byte[14]; in.readFully(h); ByteBuffer b = ByteBuffer.wrap(h); b.getShort(); b.getInt(); what[0] = b.getInt(); int n = b.getInt(); if (n < 28 || n > 65536) throw new IOException("odd answer"); byte[] d = new byte[n + 4]; in.readFully(d); return code(gcm(key, Arrays.copyOf(d, 12), h, Arrays.copyOfRange(d, 12, n), false)); }
        if (p != 0x55AA) throw new IOException("odd answer"); in.readInt(); what[0] = in.readInt(); int n = in.readInt(), tail = four ? 36 : 8; if (n < tail || n > 65536) throw new IOException("odd answer"); byte[] d = new byte[n]; in.readFully(d); d = code(Arrays.copyOf(d, n - tail)); if (d.length > 15 && d[0] == '3' && d[1] == '.') d = Arrays.copyOfRange(d, 15, d.length); if (d.length == 0 || d[0] == '{' || d.length % 16 != 0) return d; return ecb(key, d, false, true);
    }
    /** Answers of a lamp start with four bytes that say "fine". */
    private static byte[] code(byte[] d) { return d.length >= 4 && d[0] == 0 && d[1] == 0 && d[2] == 0 ? Arrays.copyOfRange(d, 4, d.length) : d; }

    private void out(int cmd, byte[] plain, byte[] key) throws Exception { s.getOutputStream().write(frame(ver, seq++, cmd, plain, key)); }
    private void connect() throws Exception {
        if (real.length != 16) throw new IOException("The key must have 16 characters"); s = new Socket(); s.connect(new InetSocketAddress(ip, 6668), 1800); s.setSoTimeout(1800); s.setTcpNoDelay(true); in = new DataInputStream(new BufferedInputStream(s.getInputStream())); ses = real; seq = 1; int[] w = new int[1];
        if (!ver.equals("3.3")) try { for (int t = 0; ; t++) { byte[] a = rnd(16); out(START, a, real); byte[] r = open(in, real, ver.equals("3.4"), w); if (w[0] != RESP || r.length < 48 || !Arrays.equals(Arrays.copyOfRange(r, 16, 48), mac(real, a))) throw new IOException("key"); byte[] b = Arrays.copyOf(r, 16), x = new byte[16]; for (int i = 0; i < 16; i++) x[i] = (byte) (a[i] ^ b[i]); byte[] k = ver.equals("3.4") ? ecb(real, x, true, false) : Arrays.copyOf(gcm(real, Arrays.copyOf(a, 12), null, x, true), 16); out(FINISH, mac(real, b), real); ses = k; if (k[0] != 0 || t > 3) break; } } catch (IOException | GeneralSecurityException e) { throw new IllegalStateException("The lamp did not accept the key"); }
        if (type == '?') { boolean old = ver.equals("3.3"); out(old ? QUERY : QUERY2, (old ? Store.o("gwId", id, "devId", id, "uid", id, "t", now()).toString() : "{}").getBytes(), ses); for (int i = 0; i < 3 && type == '?'; i++) { String r; try { r = new String(open(in, ses, ver.equals("3.4"), w), StandardCharsets.UTF_8); } catch (GeneralSecurityException e) { throw new IllegalStateException("The lamp did not accept the key"); } catch (SocketTimeoutException e) { break; } int q = r.indexOf('{'); if (q < 0) { if (r.contains("unvalid") && old) throw new IllegalStateException("The lamp did not accept the key"); continue; } JSONObject o = new JSONObject(r.substring(q)), d = o.optJSONObject("dps"); if (d == null && o.optJSONObject("data") != null) d = o.optJSONObject("data").optJSONObject("dps"); seen |= d != null; if (d != null) { type = plug ? 'P' : d.has("20") ? 'B' : d.opt("2") instanceof String ? 'A' : 'P'; while (gangs < 6 && d.opt(String.valueOf(gangs + 1)) instanceof Boolean) gangs++; } } if (type == '?') type = plug ? 'P' : 'B'; }
    }
    private static String now() { return String.valueOf(System.currentTimeMillis() / 1000); }
    private void close() { try { if (s != null) s.close(); } catch (IOException ignored) {} s = null; }
    /** Finds out which version the lamp speaks and whether the key is right. */
    static String probe(String ip, String id, String key, String ver) throws Exception { Exception last = null; Set<String> l = new LinkedHashSet<>(); if (!ver.isEmpty()) l.add(ver); Collections.addAll(l, "3.3", "3.4", "3.5"); for (String v : l) { if (!v.equals("3.3") && !v.equals("3.4") && !v.equals("3.5")) continue; Tuya t = new Tuya(ip, id, key, v, false); try { t.connect(); if (t.seen) return v; } catch (Exception e) { if (last == null || e instanceof IllegalStateException) last = e; if (e instanceof ConnectException || e instanceof NoRouteToHostException) break; } finally { t.close(); } } if (last != null) throw last; throw new IOException("The lamp did not accept the key"); }
    void set(int r, int g, int b, float[] v, int br, boolean off) throws Exception {
        for (int t = 0; ; t++) try {
            if (s == null) connect(); JSONObject d = new JSONObject(); boolean white = v[1] < .06f; if (type == 'B') { d.put("20", !off); if (!off && white) d.put("21", "white").put("22", Math.max(10, br * 10)).put("23", 1000); else if (!off) d.put("21", "colour").put("24", String.format("%04x%04x%04x", (int) v[0], (int) (v[1] * 1000), Math.max(10, (int) (v[2] * br * 10)))); }
            else { for (int i = 1; i <= (type == 'P' ? gangs : 1); i++) d.put(String.valueOf(i), !off); if (type == 'A' && !off) { if (white) d.put("2", "white").put("3", Math.max(25, br * 255 / 100)).put("4", 255); else d.put("2", "colour").put("5", String.format("%02x%02x%02x%04x%02x%02x", r * br / 100, g * br / 100, b * br / 100, (int) v[0], (int) (v[1] * 255), Math.max(1, (int) (v[2] * br * 2.55f)))); } }
            boolean old = ver.equals("3.3"); long sec = System.currentTimeMillis() / 1000; out(old ? CONTROL : CONTROL2, (old ? Store.o("devId", id, "uid", id, "t", String.valueOf(sec), "dps", d) : Store.o("protocol", 5, "t", sec, "data", Store.o("dps", d))).toString().getBytes(), ses);
            s.setSoTimeout(500); try { int[] w = new int[1]; do open(in, ses, ver.equals("3.4"), w); while (in.available() > 0); } catch (SocketTimeoutException ignored) {} finally { if (s != null) s.setSoTimeout(1800); } return;
        } catch (IOException | GeneralSecurityException e) { close(); if (t > 0) throw e; } catch (IllegalStateException e) { close(); throw e; }
    }

    // ---- these lamps call out their name every few seconds ----
    static void listen(String one, Device.Found f, int port) {
        try (DatagramSocket u = new DatagramSocket(null)) { u.setReuseAddress(true); u.setBroadcast(true); u.bind(new InetSocketAddress(port)); u.setSoTimeout(500); byte[] key = MessageDigest.getInstance("MD5").digest("yGAdlopoPVldABfn".getBytes()); long end = System.currentTimeMillis() + 9000;
            while (System.currentTimeMillis() < end) { DatagramPacket p = new DatagramPacket(new byte[2048], 2048); try { u.receive(p); } catch (SocketTimeoutException e) { continue; } String ip = p.getAddress().getHostAddress(); if (one != null && !one.equals(ip)) continue;
                try { String r = new String(open(new DataInputStream(new ByteArrayInputStream(p.getData(), 0, p.getLength())), key, false, new int[1]), StandardCharsets.UTF_8); JSONObject o = new JSONObject(r.substring(r.indexOf('{'), r.lastIndexOf('}') + 1)); if (!o.has("gwId")) continue; Device d = new Device("tuya", ip, "Smart Life lamp"); d.id = o.optString("gwId"); d.ver = o.optString("version", "3.3"); f.got(d); } catch (Exception ignored) {} }
        } catch (Exception e) { android.util.Log.i("Valkyr", "search " + port + ": " + e); }
    }
}
