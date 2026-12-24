package app.deckhand;
import android.graphics.Bitmap; import org.json.*; import java.util.*;

/** The newest numbers from the PC and their history for the graphs. */
final class Data {
    static final int N = 1300; static final String[] KEYS = {"gt", "ct", "gu", "cu", "fps", "low", "ram", "vram", "dn", "up", "gp", "cp", "in", "gw", "rd", "wr"}; final Map<String, float[]> hist = new HashMap<>(); final long[] at = new long[N]; int head, count; final Map<String, float[]> range = new HashMap<>();
    JSONObject s, top, hello, lights, med; JSONArray mix, outs; float[] peaks = new float[0]; Bitmap art; boolean micMuted; int vol = -1; boolean volMuted; long medAt, mixAt; String fg = "";
    Data() { for (String k : KEYS) { hist.put(k, new float[N]); range.put(k, new float[]{Float.NaN, Float.NaN}); } }
    void clear() { s = top = null; med = null; art = null; mix = null; peaks = new float[0]; }
    static float f(JSONObject o, String a, String b) { JSONObject x = o == null ? null : b == null ? o : o.optJSONObject(a); return x == null ? Float.NaN : (float) x.optDouble(b == null ? a : b, Double.NaN); }
    float now(String k) { return at(s, k); }
    private static float at(JSONObject s, String k) { switch (k) { case "gt": return f(s, "g", "t"); case "gu": return f(s, "g", "u"); case "gp": return f(s, "g", "p"); case "gf": return f(s, "g", "f"); case "gm": return f(s, "g", "m"); case "gv": return f(s, "g", "v"); case "ct": return f(s, "c", "t"); case "cu": return f(s, "c", "u"); case "cp": return f(s, "c", "p"); case "cf": return f(s, "c", "f"); case "in": case "gw": return f(s, "n", k); case "ram": return f(s, "r", null) * 100 / f(s, "rt", null); case "vram": return f(s, "g", "v") * 100 / f(s, "g", "vt"); default: return f(s, k, null); } }
    void put(JSONObject o) {
        long was = count > 0 ? at[idx(0)] : 0; if (was > 0 && System.currentTimeMillis() - was > 12000) { at[head] = was + 1; for (String k : KEYS) hist.get(k)[head] = Float.NaN; head = (head + 1) % N; if (count < N) count++; }       // nothing was measured in between: the lines stop there
        s = o; at[head] = System.currentTimeMillis(); for (String k : KEYS) { float v = now(k); hist.get(k)[head] = v; if (!Float.isNaN(v)) { float[] r = range.get(k); r[0] = Float.isNaN(r[0]) ? v : Math.min(r[0], v); r[1] = Float.isNaN(r[1]) ? v : Math.max(r[1], v); } } head = (head + 1) % N; if (count < N) count++; }
    void resetRange() { for (float[] r : range.values()) r[0] = r[1] = Float.NaN; }
    int idx(int back) { return (head - 1 - back + 2 * N) % N; }
    boolean playing() { return med != null && med.optInt("on") == 1 && med.optInt("play") == 1; }
    double pos() { if (med == null) return 0; double p = med.optDouble("pos", 0); if (playing()) p += (System.currentTimeMillis() - medAt) / 1000.0; return Math.min(p, med.optDouble("dur", 0)); }
    static String n0(float v) { return Float.isNaN(v) ? "--" : String.valueOf(Math.round(v)); }
    static String rate(float v) { return Float.isNaN(v) ? "--" : v >= 1e6 ? String.format(Locale.US, "%.1f MB/s", v / 1e6) : String.format(Locale.US, "%.0f KB/s", v / 1e3); }
    static String gb(float mb) { return Float.isNaN(mb) ? "--" : String.format(Locale.US, "%.1f", mb / 1024); }
}
