package app.deckhand;
import android.graphics.Color; import android.os.*; import org.json.*; import java.util.*;

/** One colour for everything: laptop keyboard, external keyboard, mouse, lamps, strips and plugs. */
final class Lights {
    final Store st; final Link link; final Data d; final List<Device> devs = new ArrayList<>(); int rgb, bright; String fx; private final Handler h = new Handler(Looper.getMainLooper()); private long lastMouse, lastLap, lastRgb; private int lastHeat = -1; private boolean mouseQ; private double phase; private String lapSent = "", kbSent = "", rgbSent = "";
    static final int[] SLOT = {0xFF0000, 0xFF6000, 0xFFD000, 0x00FF00, 0x00FFFF, 0x0000FF, 0x9000FF, 0xFFFFFF};      // colours the external keyboard has built in
    Lights(Store s, Link l, Data d) { st = s; link = l; this.d = d; rgb = s.num("rgb", 0xFF2010); bright = s.num("bright", 100); fx = s.str("fx", "static"); try { JSONArray a = new JSONArray(s.str("bulbs", "[]")); for (int i = 0; i < a.length(); i++) devs.add(Device.of(a.getJSONObject(i))); } catch (JSONException ignored) {} Cloud.use(s.str("tyid", ""), s.str("tykey", "")); Device.save = () -> h.post(this::saveDevs); }
    /** Keys from older versions name a device in full. They get the short mark instead. */
    void tags() { boolean n = false; for (int i = 0; i < st.pages.length(); i++) { JSONObject m = st.page(i) == null ? null : st.page(i).optJSONObject("k"); if (m != null) for (Iterator<String> t = m.keys(); t.hasNext(); ) { JSONObject k = m.optJSONObject(t.next()); JSONArray a = k == null ? null : k.optJSONArray("a"); for (int j = 0; a != null && j < a.length(); j++) { JSONObject s = a.optJSONObject(j); if (s != null && s.optString("k").equals("dev") && !s.optString("v").contains("|#")) for (Device b : devs) if (b.uid().equals(s.optString("v"))) try { s.put("v", b.tag()); n = true; } catch (JSONException ignored) {} } } } if (n) st.save(); }
    void saveDevs() { JSONArray a = new JSONArray(); for (Device b : devs) a.put(b.json()); st.str("bulbs", a.toString(), true); }
    int has(String dev) { return d.lights == null ? 0 : d.lights.optInt(dev); }
    boolean use(String dev) { return st.on("use_" + dev, true); } void use(String dev, boolean v) { st.on("use_" + dev, v, true); lapSent = kbSent = rgbSent = ""; if (v) apply(true); }
    private void pc(String dev, String f, int c, int br, boolean save) { link.send(Store.o("t", "light", "n", 900, "dev", dev, "fx", f, "c", c & 0xFFFFFF, "br", br, "save", save ? 1 : 0)); }
    static int slot(int c) { int b = 0; double bd = 1e9; float[] h = new float[3]; Color.colorToHSV(0xFF000000 | c, h); if (h[1] < .25f) return 7; for (int i = 0; i < 7; i++) { float[] k = new float[3]; Color.colorToHSV(0xFF000000 | SLOT[i], k); double x = Math.abs(h[0] - k[0]); x = Math.min(x, 360 - x); if (x < bd) { bd = x; b = i; } } return b; }
    void set(int c, boolean fin) { rgb = c & 0xFFFFFF; if (fx.equals("off") || fx.equals("rainbow") || fx.equals("heat")) fx = "static"; apply(fin); }
    void effect(String f) { fx = f; lastHeat = -1; phase = 0; lapSent = kbSent = rgbSent = ""; apply(true); }
    void level(int b, boolean fin) { bright = Math.max(1, Math.min(100, b)); if (fx.equals("off")) fx = "static"; apply(fin); }
    /** Runs a key or a button: "FF2010 static", "rainbow", "off"... */
    void run(String v) { String[] p = v.split(" "); if (p[0].length() == 6 && !p[0].equals("static")) try { rgb = Integer.parseInt(p[0], 16); effect(p.length > 1 ? p[1] : "static"); return; } catch (NumberFormatException ignored) {} effect(fx.equals(p[0]) && p[0].equals("off") ? "static" : p[0]); }
    void apply(boolean fin) {
        if (fin) { st.on("touched", true, true); st.num("rgb", rgb, true); st.num("bright", bright, true); st.str("fx", fx, true); } h.removeCallbacks(tick); boolean moving = fx.equals("breathe") || fx.equals("rainbow") || fx.equals("heat"); if (moving) { h.post(tick); if (!fx.equals("heat")) slow(true); for (Device b : devs) if (b.on && b.slow()) b.set(rgb, bright, false, 150); return; } boolean off = fx.equals("off"); mouse(off ? "off" : "static", rgb, bright, fin); for (Device b : devs) if (b.on) b.set(rgb, bright, off, 150); slow(fin);
    }
    /** The two keyboards: the laptop one takes a few changes a second at most, the external one only knows eight colours. */
    private void slow(boolean fin) {
        boolean off = fx.equals("off"); long t = SystemClock.uptimeMillis(); int c = fx.equals("heat") ? heat() : rgb; String key = off + "/" + c + "/" + bright;
        if (link.up() && has("laptop") == 2 && use("laptop") && !key.equals(lapSent) && (fin || t - lastLap > 350)) { lastLap = t; lapSent = key; pc("laptop", off ? "off" : "static", c, bright, true); }
        if (link.up() && has("orgb") > 0 && use("orgb") && !key.equals(rgbSent) && (fin || t - lastRgb > 200)) { lastRgb = t; rgbSent = key; pc("orgb", off ? "off" : "static", c, bright, fin); }
        String kf = fx.equals("breathe") ? "breathe" : fx.equals("rainbow") ? "rainbow" : off ? "off" : "static", kk = kf + slot(c) + "/" + bright; if (fin && link.up() && has("kb") == 2 && use("kb") && !kk.equals(kbSent)) { kbSent = kk; pc("kb", kf, slot(c), bright, true); }
    }
    private void mouse(String f, int c, int br, boolean save) { if (!link.up() || has("mouse") != 2 || !use("mouse")) return; long t = SystemClock.uptimeMillis(); if (!save && t - lastMouse < 60) { if (!mouseQ) { mouseQ = true; h.postDelayed(() -> { mouseQ = false; if (!fx.equals("breathe") && !fx.equals("rainbow")) mouse(fx.equals("off") ? "off" : "static", fx.equals("heat") ? heat() : rgb, bright, false); }, 70); } return; } lastMouse = t; pc("mouse", f, c, br, save); }
    int heat() { float t = d.now("gt"); if (Float.isNaN(t)) t = d.now("ct"); if (Float.isNaN(t)) return rgb; int k = Math.round(t / 3) * 3; float x = k; return (x < 45 ? 0x1450FF : x < 60 ? G.mix(0xFF1450FF, 0xFF18E04A, (x - 45) / 15) : x < 75 ? G.mix(0xFF18E04A, 0xFFFF9000, (x - 60) / 15) : G.mix(0xFFFF9000, 0xFFFF1008, (x - 75) / 12)) & 0xFFFFFF; }
    /** What the lights show right now, for drawing. */
    int shown() { if (fx.equals("off")) return 0xFF20242A; if (fx.equals("heat")) return 0xFF000000 | heat(); if (fx.equals("rainbow")) return Color.HSVToColor(new float[]{(float) (phase * 360 % 360), 1, 1}); return 0xFF000000 | rgb; }
    boolean pulseStill() { return !fx.equals("breathe") && !fx.equals("rainbow"); }
    float pulse() { return fx.equals("breathe") ? (float) (.55 - .45 * Math.cos(phase * 2 * Math.PI)) : 1; }
    /** Moving effects are led by the phone, so mouse and lamps change together. */
    private final Runnable tick = new Runnable() { public void run() {
        if (fx.equals("heat")) { int c = heat(); if (c != lastHeat) { lastHeat = c; mouse("static", c, bright, false); for (Device b : devs) if (b.on && !b.plug()) b.set(c, bright, false, 800); slow(true); } h.postDelayed(this, 3000); return; }
        boolean rb = fx.equals("rainbow"); if (!rb && !fx.equals("breathe")) return; int gap = 250; phase = (phase + gap / (rb ? 16000.0 : 4000.0)) % 1; int c = rb ? shown() & 0xFFFFFF : rgb, br = rb ? bright : Math.max(2, Math.round(bright * pulse())); mouse("static", c, br, false); for (Device b : devs) if (b.on && !b.slow()) b.set(c, br, false, gap); h.postDelayed(this, gap);
    } };
    /** The phone is leaving: hand the moving effects over to the mouse itself. */
    void leave() { h.removeCallbacks(tick); if ((fx.equals("rainbow") || fx.equals("breathe")) && link.up() && has("mouse") == 2 && use("mouse")) pc("mouse", fx, rgb, bright, false); }
    void back() { lapSent = kbSent = rgbSent = ""; lastHeat = -1; if (st.on("touched", false)) apply(false); if (st.on("touched", false) && fx.equals("static")) slow(true); }
}
