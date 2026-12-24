package app.deckhand;
import android.annotation.SuppressLint; import android.bluetooth.*; import android.bluetooth.le.*; import android.content.*; import android.content.pm.PackageManager; import android.os.*; import java.io.IOException; import java.util.*; import java.util.concurrent.*;

/** Strips and lamps with Bluetooth, spoken to straight from the phone. They have no common language, so the app knows the usual ones and lets the owner's eyes decide which one works. */
@SuppressLint("MissingPermission") @SuppressWarnings("deprecation")
final class Ble extends BluetoothGattCallback {
    static Context ctx; private static final Map<String, Ble> ALL = new ConcurrentHashMap<>(); private static final Map<String, BluetoothDevice> SEEN = new ConcurrentHashMap<>();
    static Ble of(String mac) { Ble b = ALL.get(mac); if (b == null) { b = new Ble(mac); Ble o = ALL.putIfAbsent(mac, b); if (o != null) b = o; } return b; }
    /** Lets go of every strip, so that its own app can have it again. */
    static void rest() { for (Ble b : ALL.values()) b.drop(); ALL.clear(); }

    // ---- may we, can we ----
    static BluetoothAdapter radio() { BluetoothManager m = ctx == null ? null : (BluetoothManager) ctx.getSystemService(Context.BLUETOOTH_SERVICE); return m == null || !ctx.getPackageManager().hasSystemFeature(PackageManager.FEATURE_BLUETOOTH_LE) ? null : m.getAdapter(); }
    static String[] needs() { return Build.VERSION.SDK_INT >= 31 ? new String[]{"android.permission.BLUETOOTH_SCAN", "android.permission.BLUETOOTH_CONNECT"} : new String[]{"android.permission.ACCESS_FINE_LOCATION"}; }
    static final int NONE = 0, ASK = 1, OFF = 2, PLACE = 3, READY = 4;
    static int state() { BluetoothAdapter a = radio(); if (a == null) return NONE; for (String s : needs()) if (ctx.checkSelfPermission(s) != PackageManager.PERMISSION_GRANTED) return ASK; if (!a.isEnabled()) return OFF; if (Build.VERSION.SDK_INT >= 28 && Build.VERSION.SDK_INT < 31) { android.location.LocationManager l = (android.location.LocationManager) ctx.getSystemService(Context.LOCATION_SERVICE); if (l != null && !l.isLocationEnabled()) return PLACE; } return READY; }

    // ---- looking around ----
    private static final java.util.regex.Pattern LIGHT = java.util.regex.Pattern.compile("(^|[^a-z])(m?elk-|modelx|led|light|lamp|strip|rgb|bulb|triones|qhm|dream~|govee|ihoment|gvh\\d|sp1\\d\\de|xrocker|jacky|xsl-|iotwf|mohuan|bj_led)", java.util.regex.Pattern.CASE_INSENSITIVE);
    /** Listens for some seconds. everything = also those that do not call themselves a light. */
    static void look(boolean everything, int ms, Device.Found f) {
        if (state() != READY) return; BluetoothLeScanner s = radio().getBluetoothLeScanner(); if (s == null) return;
        ScanCallback c = new ScanCallback() { @Override public void onScanResult(int t, ScanResult r) { ScanRecord q = r.getScanRecord(); if (q == null) return; String mac = r.getDevice().getAddress(), n = q.getDeviceName(); SEEN.put(mac, r.getDevice()); n = n == null ? "" : n.trim();
            byte[] tu = q.getManufacturerSpecificData(0x07D0); if (tu != null && tu.length > 6 && (tu[0] & 0x80) == 0 && q.getServiceUuids() != null) { String u = q.getServiceUuids().toString(); if (u.contains("0000fd50") || u.contains("0000a201")) { f.got(new Device("setup", mac, "Smart Life / Wipro device")); return; } }
            if (n.isEmpty() || !everything && !LIGHT.matcher(n).find()) return; Device d = new Device("ble", mac, everything ? n : nice(n)); d.id = n; f.got(d); } };
        try { s.startScan(null, new ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build(), c); Thread.sleep(ms); } catch (InterruptedException | RuntimeException e) { android.util.Log.i("Valkyr", "bluetooth: " + e); } finally { try { s.stopScan(c); } catch (RuntimeException ignored) {} }
    }
    static String nice(String n) { String l = n.toLowerCase(Locale.ROOT); return l.startsWith("govee") || l.startsWith("ihoment") || l.startsWith("gvh") ? "Govee light" : l.contains("bulb") || l.contains("lamp") ? "Bluetooth lamp" : "LED strip"; }

    // ---- one strip ----
    private final String mac; private final LinkedBlockingQueue<String> ev = new LinkedBlockingQueue<>(); private volatile BluetoothGatt gatt; private volatile boolean up; private boolean on; private int bright = -1, seq; private String said = ""; private long lost;
    private Ble(String mac) { this.mac = mac; }
    @Override public void onConnectionStateChange(BluetoothGatt g, int st, int now) { if (g != gatt) { g.close(); return; } if (now == BluetoothProfile.STATE_CONNECTED && st == BluetoothGatt.GATT_SUCCESS) { if (!g.discoverServices()) ev.offer("down"); } else if (now == BluetoothProfile.STATE_DISCONNECTED) { up = false; gatt = null; g.close(); ev.offer("down"); } }
    @Override public void onServicesDiscovered(BluetoothGatt g, int st) { if (g == gatt) ev.offer(st == BluetoothGatt.GATT_SUCCESS ? "ready" : "down"); }
    @Override public void onCharacteristicWrite(BluetoothGatt g, BluetoothGattCharacteristic c, int st) { if (g == gatt) ev.offer(st == BluetoothGatt.GATT_SUCCESS ? "wrote" : "down"); }
    private void drop() { BluetoothGatt g = gatt; gatt = null; up = false; if (g != null) try { g.disconnect(); g.close(); } catch (RuntimeException ignored) {} }
    private boolean await(String what, int ms) { long end = SystemClock.uptimeMillis() + ms; try { for (long w; (w = end - SystemClock.uptimeMillis()) > 0; ) { String s = ev.poll(w, TimeUnit.MILLISECONDS); if (what.equals(s)) return true; if (s == null || s.equals("down")) return false; } } catch (InterruptedException ignored) {} return false; }
    private void connect() throws IOException {
        if (up && gatt != null) return; int s = state(); if (s != READY) throw new IOException(s == ASK ? "Bluetooth is not allowed yet. Tap \"Add more devices\"" : s == OFF ? "Bluetooth is off on this phone" : s == PLACE ? "Switch on the location of this phone" : "This phone has no Bluetooth for lights"); if (SystemClock.elapsedRealtime() - lost < 12000 && lost > 0) throw new IOException("Not in reach, or its own app holds it");
        for (int t = 0; t < 2; t++) { drop(); ev.clear(); BluetoothDevice d = SEEN.get(mac); if (d == null || t > 0) { look(true, t > 0 ? 5000 : 2500, x -> {}); d = SEEN.get(mac); } if (d == null) d = radio().getRemoteDevice(mac); gatt = d.connectGatt(ctx, false, this, BluetoothDevice.TRANSPORT_LE); if (gatt != null && await("ready", 9000)) { up = true; on = false; bright = -1; said = ""; lost = 0; return; } }
        drop(); lost = SystemClock.elapsedRealtime(); throw new IOException("Not in reach, or its own app holds it");
    }
    private void put(BluetoothGattCharacteristic c, byte[] b) throws IOException {
        BluetoothGatt g = gatt; if (g == null) throw new IOException("The connection broke"); ev.clear(); int type = (c.getProperties() & BluetoothGattCharacteristic.PROPERTY_WRITE_NO_RESPONSE) != 0 ? BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE : BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT; boolean ok; if (Build.VERSION.SDK_INT >= 33) ok = g.writeCharacteristic(c, b, type) == BluetoothStatusCodes.SUCCESS; else { c.setWriteType(type); c.setValue(b); ok = g.writeCharacteristic(c); } if (!ok || !await("wrote", 2500)) throw new IOException("The connection broke");
    }

    // ---- the languages ----
    static byte[] x(String h, int... v) { String[] p = h.split(" "); byte[] b = new byte[p.length]; for (int i = 0, k = 0; i < p.length; i++) b[i] = (byte) (p[i].equals("..") ? v[k++] : Integer.parseInt(p[i], 16)); return b; }
    private byte[] net(byte[] c) { byte[] m = Arrays.copyOf(c, c.length + 1); int s = 0; for (byte q : c) s += q & 255; m[c.length] = (byte) s; byte[] r = new byte[8 + m.length]; r[1] = (byte) seq++; r[2] = (byte) 0x80; r[5] = (byte) m.length; r[6] = (byte) (m.length + 1); r[7] = 0x0B; System.arraycopy(m, 0, r, 8, m.length); return r; }
    private static byte[] gov(int... v) { byte[] r = new byte[20]; r[0] = 0x33; int s = 0x33; for (int i = 0; i < v.length; i++) { r[i + 1] = (byte) v[i]; s ^= v[i] & 255; } r[19] = (byte) s; return r; }
    private static byte[] hello(String w) { return w.equals("melk") ? x("7E 07 83") : w.equals("sp") ? x("01 B7 E3 D5") : null; }
    private byte[] power(String w, boolean o) {
        switch (w) { case "melk": case "elk": return o ? x("7E 04 04 F0 00 01 FF 00 EF") : x("7E 04 04 00 00 00 FF 00 EF"); case "elkb": return o ? x("7E 00 04 01 00 00 00 00 EF") : x("7E 00 04 00 00 00 FF 00 EF"); case "led": return x("7E FF 04 .. FF FF FF FF EF", o ? 1 : 0); case "led4": return o ? x("7E 04 04 01 FF FF FF 00 EF") : x("7E 04 04 00 00 00 00 00 EF"); case "xr": return x("7B FF 04 .. FF FF FF FF BF", o ? 1 : 0); case "tri": return o ? x("CC 23 33") : x("CC 24 33"); case "bj": return x("69 96 02 01 ..", o ? 1 : 0); case "sp": return o ? x("FA 0E C7 AA") : x("B0 4F C2 AB"); case "net": return net(x("3B .. 00 00 00 00 00 00 00 32 00 00", o ? 0x23 : 0x24)); case "net2": return net(x("71 .. 0F", o ? 0x23 : 0x24)); default: return gov(1, o ? 1 : 0); }
    }
    /** The order for a brightness from 1 to 100, or null where it is part of the colour. */
    private byte[] level(String w, int b) { switch (w) { case "melk": return x("7E 04 01 .. 01 FF FF 00 EF", b); case "elk": return x("7E 04 01 .. 01 FF 02 01 EF", b); case "elkb": return x("7E 04 01 .. FF 00 FF 00 EF", b); case "led": return x("7E FF 01 .. 00 FF FF FF EF", b); case "led4": return x("7E 04 01 .. FF FF FF 00 EF", b); case "xr": return x("7B 04 01 .. FF FF FF FF BF", b); case "sp": return x(".. ED 29 2A", b * 255 / 100); default: return null; } }
    private byte[] color(String w, int r, int g, int b) {
        switch (w) { case "melk": case "elkb": return x("7E 00 05 03 .. .. .. 00 EF", r, g, b); case "elk": return x("7E 07 05 03 .. .. .. 10 EF", r, g, b); case "led": return x("7E FF 05 03 .. .. .. FF EF", r, g, b); case "led4": return x("7E 07 05 03 .. .. .. 00 EF", r, g, b); case "xr": return x("7B FF 05 03 .. .. .. FF BF", r, g, b); case "tri": return x("56 .. .. .. 00 F0 AA", r, g, b); case "bj": return x("69 96 05 02 .. .. ..", r, g, b); case "sp": return x(".. .. .. 1E", r, g, b); case "net": { float[] v = new float[3]; android.graphics.Color.RGBToHSV(r, g, b, v); int q = Math.round(v[0]) % 360 << 7 | Math.round(v[1] * 100); return net(x("3B A1 .. .. .. 00 00 00 00 00 00 00", q >> 8, q, Math.round(v[2] * 100))); } case "net2": return net(x("31 .. .. .. 00 00 F0 0F", r, g, b)); case "gov2": return gov(5, 0x15, 1, r, g, b, 0, 0, 0, 0, 0, 0xFF, 0x7F); case "gov3": return gov(5, 0x0D, r, g, b); default: return gov(5, 2, r, g, b); }
    }
    private static String shrt(BluetoothGattCharacteristic c) { String u = c.getUuid().toString(); return u.endsWith("-0000-1000-8000-00805f9b34fb") ? u.substring(4, 8) : u.endsWith("0a0b0c0d2b11") ? "2b11" : u; }
    private static final List<String> KNOWN = Arrays.asList("fff3", "ffe1", "ffd9", "ffe9", "ff01", "ee01", "2b11");
    /** Every way that may fit this strip, the likeliest first: {characteristic, language}. */
    synchronized List<String[]> ways(String name) throws IOException {
        lost = 0; connect(); BluetoothGatt g = gatt; if (g == null) throw new IOException("The connection broke"); List<BluetoothGattCharacteristic> l = new ArrayList<>(); for (BluetoothGattService s : g.getServices()) for (BluetoothGattCharacteristic c : s.getCharacteristics()) if ((c.getProperties() & 12) != 0 && !shrt(c).startsWith("2a")) l.add(c);
        l.sort(Comparator.comparingInt(c -> { int i = KNOWN.indexOf(shrt(c)); return i < 0 ? 99 : i; })); String n = name.toLowerCase(Locale.ROOT); List<String[]> r = new ArrayList<>();
        for (BluetoothGattCharacteristic c : l) { String w; switch (shrt(c)) { case "fff3": w = n.startsWith("melk") || n.startsWith("modelx") ? "melk elk elkb" : n.startsWith("elk-bulb") || n.startsWith("elk-lamp") ? "elkb elk melk" : "elk elkb melk"; break; case "ffe1": w = n.startsWith("sp1") ? "sp" : n.startsWith("xrocker") ? "xr" : n.startsWith("led-") || n.startsWith("jacky") ? "led4 led elkb" : "elkb led led4 xr tri sp"; break; case "ffd9": case "ffe9": w = "tri"; break; case "ff01": w = "net net2"; break; case "ee01": w = "bj"; break; case "2b11": w = "gov gov3 gov2"; break; default: w = r.isEmpty() ? "elk elkb tri bj led" : ""; } for (String q : w.split(" ")) if (!q.isEmpty()) r.add(new String[]{c.getUuid().toString(), q}); }
        if (r.isEmpty()) throw new IOException("Nothing on it can be switched"); return r;
    }
    /** ord says which colour each of the three slots really lights, because some strips are wired the other way round. */
    synchronized void set(String way, String ch, String ord, int r, int g, int b, int br, boolean off) throws IOException {
        for (int t = 0; ; t++) try {
            connect(); BluetoothGatt q = gatt; if (q == null) throw new IOException("The connection broke"); BluetoothGattCharacteristic c = null; for (BluetoothGattService s : q.getServices()) for (BluetoothGattCharacteristic e : s.getCharacteristics()) if (e.getUuid().toString().equals(ch)) c = e; if (c == null) throw new IllegalStateException("It does not listen any more. Set it up again");
            if (!said.equals(way)) { byte[] h = hello(way); if (h != null) { put(c, h); if (way.equals("melk")) put(c, x("7E 04 04")); } said = way; on = false; bright = -1; }
            if (off) { put(c, power(way, false)); on = false; return; } if (!on) { put(c, power(way, true)); on = true; } byte[] l = level(way, br); if (l == null) { r = r * br / 100; g = g * br / 100; b = b * br / 100; } else if (br != bright) { put(c, l); bright = br; }
            int[] v = new int[3]; for (int i = 0; i < 3; i++) { char k = ord.length() == 3 ? ord.charAt(i) : "rgb".charAt(i); v[i] = k == 'r' ? r : k == 'g' ? g : b; } put(c, color(way, v[0], v[1], v[2])); return;
        } catch (IOException e) { drop(); if (t > 0 || lost > 0) throw e; }
    }
}
