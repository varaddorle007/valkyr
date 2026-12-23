package app.deckhand;
import android.content.*; import android.graphics.*; import android.os.Build; import android.provider.Settings; import android.util.Base64; import org.json.*; import java.io.*; import java.security.SecureRandom; import java.util.*;

/** Everything that is remembered: the paired PC, the keys on every page, lights and settings. Stays on the phone. */
final class Store {
    final Context ctx; final SharedPreferences sp; final byte[] me; JSONArray pages; final Map<String, Bitmap> icons = new HashMap<>(); private final Set<String> asked = new HashSet<>();
    Store(Context c) { ctx = c; sp = c.getSharedPreferences("deck", 0); String s = sp.getString("me", null); if (s == null) { byte[] b = new byte[16]; new SecureRandom().nextBytes(b); s = Base64.encodeToString(b, 2); sp.edit().putString("me", s).apply(); } me = Base64.decode(s, 2); try { pages = new JSONArray(sp.getString("pages", "[]")); } catch (JSONException e) { pages = new JSONArray(); } }
    String phoneName() { String n = null; try { n = Settings.Global.getString(ctx.getContentResolver(), "device_name"); } catch (Exception ignored) {} return n != null && !n.isEmpty() ? n : Build.MANUFACTURER + " " + Build.MODEL; }
    static String hex(byte[] b) { StringBuilder s = new StringBuilder(); for (byte x : b) s.append(String.format("%02x", x)); return s.toString(); }
    byte[] pcKey(byte[] id) { return hex(id).equals(sp.getString("pc", "")) ? Base64.decode(sp.getString("key", ""), 2) : null; }
    boolean paired() { return !sp.getString("pc", "").isEmpty(); }
    String pcName() { return sp.getString("pcname", "PC"); }
    void savePc(byte[] id, String name, byte[] key) { sp.edit().putString("pc", hex(id)).putString("pcname", name).putString("key", Base64.encodeToString(key, 2)).commit(); }
    void forgetPc() { sp.edit().remove("pc").remove("key").remove("pcname").apply(); }
    int num(String k, int d) { return sp.getInt(k, d); } void num(String k, int v, boolean x) { sp.edit().putInt(k, v).apply(); }
    boolean on(String k, boolean d) { return sp.getBoolean(k, d); } void on(String k, boolean v, boolean x) { sp.edit().putBoolean(k, v).apply(); }
    String str(String k, String d) { return sp.getString(k, d); } void str(String k, String v, boolean x) { sp.edit().putString(k, v).apply(); }
    void save() { sp.edit().putString("pages", pages.toString()).apply(); }

    // ---- keys ----
    JSONObject page(int i) { return pages.optJSONObject(i); }
    JSONObject key(int pg, int row, int col) { JSONObject p = page(pg); return p == null ? null : p.optJSONObject("k") == null ? null : p.optJSONObject("k").optJSONObject(row + "," + col); }
    void key(int pg, int row, int col, JSONObject k) { try { JSONObject p = page(pg), m = p.optJSONObject("k"); if (m == null) p.put("k", m = new JSONObject()); if (k == null) m.remove(row + "," + col); else m.put(row + "," + col, k); } catch (JSONException ignored) {} save(); }
    static JSONObject o(Object... kv) { JSONObject o = new JSONObject(); try { for (int i = 0; i < kv.length; i += 2) o.put((String) kv[i], kv[i + 1]); } catch (JSONException ignored) {} return o; }
    static JSONObject k(String title, String icon, int col, Object... kv) { JSONArray a = new JSONArray(); for (int i = 0; i < kv.length; i += 2) a.put(o("k", kv[i], "v", kv[i + 1])); return o("t", title, "i", icon, "c", col, "a", a); }

    /** First connection: builds four useful pages from the programs this PC really has. */
    void seed(JSONArray apps) {
        List<JSONObject> own = new ArrayList<>(); String[][] want = {{"steam", "Steam"}, {"discord", "Discord"}, {"spotify", "Spotify"}, {"brave|google chrome|opera gx browser|firefox|microsoft edge", "Browser"}, {"file explorer", "Files"}, {"obs studio", "OBS"}, {"valorant", "VALORANT"}, {"epic games launcher", "Epic"}, {"whatsapp", "WhatsApp"}, {"visual studio code", "VS Code"}, {"unity hub", "Unity"}, {"calculator", "Calculator"}, {"notepad", "Notepad"}};
        for (String[] w : want) { JSONArray best = null; for (String n : w[0].split("\\|")) { for (int i = 0; i < apps.length(); i++) { JSONArray a = apps.optJSONArray(i); String t = a.optString(1).toLowerCase(Locale.ROOT); if (t.equals(n) || (n.equals("obs studio") && t.startsWith(n))) best = a; } if (best != null) break; } if (best != null) { JSONObject q = k(w[1], "app:" + best.optString(0), 0xFF2A3444, "app", best.optString(0)); try { q.optJSONArray("a").optJSONObject(0).put("n", best.optString(1)); } catch (JSONException ignored) {} own.add(q); } }
        pages = new JSONArray(); int R = 0xFFE5402A, T = 0xFF138F86, B = 0xFF2B62D9, P = 0xFF7A46D6, S = 0xFF38424F, O = 0xFFC76A14, GR = 0xFF2C9148; JSONObject m = page0("MAIN"), g = page0("GAME"), l = page0("LIGHTS"), y = page0("SYSTEM");
        for (int i = 0; i < 5 && i < own.size(); i++) put(m, 0, i, own.get(i));
        put(m, 1, 0, k("Previous", "skip_previous", S, "med", "prev")); put(m, 1, 1, k("Play", "play_arrow", GR, "med", "toggle")); put(m, 1, 2, k("Next", "skip_next", S, "med", "next")); put(m, 1, 3, k("Mic", "mic", R, "sys", "micmute")); put(m, 1, 4, k("Mute", "volume_off", S, "sys", "mute"));
        put(m, 2, 0, k("Snip", "content_cut", B, "sys", "snip")); put(m, 2, 1, k("Desktop", "desktop_windows", S, "sys", "desktop")); put(m, 2, 2, k("Tasks", "memory", S, "sys", "tasks")); put(m, 2, 3, k("All red", "palette", R, "light", "FF2010 static")); put(m, 2, 4, k("Lock", "lock", O, "sys", "lock"));
        put(g, 0, 0, k("GPU", "", T, "stat", "gt")); put(g, 0, 1, k("CPU", "", O, "stat", "ct")); put(g, 0, 2, k("FPS", "", R, "stat", "fps")); put(g, 0, 3, k("RAM", "", P, "stat", "ram")); put(g, 0, 4, k("Clock", "", S, "stat", "clock"));
        put(g, 1, 0, k("Save clip", "videocam", R, "sys", "clip")); put(g, 1, 1, k("Record", "fiber_manual_record", R, "sys", "record")); put(g, 1, 2, k("Screenshot", "screenshot", B, "sys", "shot")); put(g, 1, 3, k("Max power", "bolt", O, "sys", "powermax")); put(g, 1, 4, k("Balanced", "speed", T, "sys", "powerbal")); for (int i = 5; i < own.size() && i < 10; i++) put(g, 2, i - 5, own.get(i));
        Object[][] c = {{"Red", 0xFFFF2010}, {"Orange", 0xFFFF6A00}, {"Yellow", 0xFFFFC400}, {"Green", 0xFF18E04A}, {"Cyan", 0xFF00D8E8}, {"Blue", 0xFF1450FF}, {"Purple", 0xFF9A20FF}, {"Pink", 0xFFFF2A90}, {"White", 0xFFFFFFFF}}; for (int i = 0; i < c.length; i++) put(l, i / 5, i % 5, k((String) c[i][0], "lightbulb", (Integer) c[i][1], "light", String.format("%06X static", (Integer) c[i][1] & 0xFFFFFF)));
        put(l, 1, 4, k("Rainbow", "auto_awesome", P, "light", "rainbow")); put(l, 2, 0, k("Breathe", "waves", B, "light", "breathe")); put(l, 2, 1, k("Heat", "local_fire_department", O, "light", "heat")); put(l, 2, 2, k("Lights off", "power_settings_new", S, "light", "off"));
        put(y, 0, 0, k("Dimmer", "brightness_low", S, "sys", "brightdown")); put(y, 0, 1, k("Brighter", "brightness_high", O, "sys", "brightup")); put(y, 0, 2, k("Vol -", "volume_down", S, "sys", "voldown")); put(y, 0, 3, k("Vol +", "volume_up", T, "sys", "volup")); put(y, 0, 4, k("Screen off", "nightlight", P, "sys", "screenoff"));
        put(y, 1, 0, k("Settings", "settings", S, "sys", "settings")); put(y, 1, 1, k("Clipboard", "content_paste", B, "sys", "clipboard")); put(y, 1, 2, k("Windows", "view_carousel", B, "sys", "taskview")); put(y, 1, 3, k("Emoji", "emoji_emotions", O, "sys", "emoji")); put(y, 1, 4, k("Close app", "close", R, "sys", "close"));
        put(y, 2, 0, k("Eco power", "battery_full", GR, "sys", "powereco")); put(y, 2, 1, k("Sleep", "bedtime", P, "sys", "sleep")); put(y, 2, 2, k("Restart", "restart_alt", O, "sys", "restart")); put(y, 2, 3, k("Shut down", "power_settings_new", R, "sys", "shutdown"));
        pages.put(m).put(g).put(l).put(y); save();
    }
    static JSONObject page0(String n) { return o("n", n, "k", new JSONObject()); }
    private static void put(JSONObject p, int r, int c, JSONObject k) { try { p.optJSONObject("k").put(r + "," + c, k); } catch (JSONException ignored) {} }

    // ---- pictures from the PC, kept so they are there next time ----
    private File file(String id) { return new File(ctx.getFilesDir(), "ic" + Integer.toHexString(id.hashCode()) + "_" + id.length() + ".png"); }
    Bitmap icon(String id, Link link) { Bitmap b = icons.get(id); if (b != null || icons.containsKey(id)) return b; File f = file(id); if (!id.startsWith("mix:") && f.exists()) { b = BitmapFactory.decodeFile(f.getPath()); if (b != null) { icons.put(id, b); return b; } } if (link.up() && asked.add(id)) link.send(o("t", "icon", "id", id)); return null; }
    void gotIcon(String id, Bitmap b, byte[] d) { icons.put(id, b); if (b != null && !id.startsWith("mix:")) try (FileOutputStream o = new FileOutputStream(file(id))) { o.write(d); } catch (IOException ignored) {} }
    void askAgain() { asked.clear(); icons.values().removeIf(Objects::isNull); }
}
