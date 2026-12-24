package app.deckhand;
import android.content.SharedPreferences; import android.os.*; import org.json.*; import java.util.*;

/** The other end of the DECK and PHONE pages in Valkyr's window on the PC. While that window is open, it gets every page, key and setting from here, and its changes are taken over at once. The phone stays the only place where all this is kept. */
final class Desk {
    private final Panel p; private final Handler h = new Handler(Looper.getMainLooper()); private boolean on; private int last; private String prog = "", said = "";
    private final SharedPreferences.OnSharedPreferenceChangeListener ear = (s, k) -> { if (KNOWN.contains(k)) soon(); }; private final Runnable all = this::all;
    /** What can be set from there, with the value it has when nobody touched it. The lock and the pairing are not in here: they belong to the phone alone. */
    private static final Object[][] SET = {{"grid", "5x3"}, {"names", true}, {"buzz", true}, {"own", 0}, {"accent", 0}, {"body", 0}, {"follow", false}, {"cover", true}, {"liquid", true}, {"lyrics", true}, {"dim", 3}, {"aod", 0}, {"aodb", 20}, {"keep", true}, {"scrhz", 60}, {"hot", 0}, {"inet", true}, {"speed", 100}, {"tap", true}, {"natural", true}, {"face", 0}, {"ckcol", 0}, {"ck24", true}, {"ckdate", true}, {"ckinfo", true}, {"cksec", true}, {"agfin", true}};
    private static final Map<String, Object> DEF = new LinkedHashMap<>(); private static final Set<String> KNOWN = new HashSet<>(Arrays.asList("pages", "scr60")); static { for (Object[] s : SET) { DEF.put((String) s[0], s[1]); KNOWN.add((String) s[0]); } }
    private static final Set<String> GRID = new HashSet<>(Arrays.asList("5x3", "6x3", "7x3", "6x4", "9x4", "8x5")), DO = new HashSet<>(Arrays.asList("app", "file", "url", "hotkey", "sys", "med", "light", "stat", "text", "page", "tab", "screen", "timer", "dev", "vm", "wait"));
    Desk(Panel p) { this.p = p; }
    void off() { if (on) p.st.sp.unregisterOnSharedPreferenceChangeListener(ear); on = false; prog = said = ""; h.removeCallbacks(all); }
    private void soon() { if (!on) return; h.removeCallbacks(all); h.postDelayed(all, 120); }

    void got(JSONObject m) {
        last = Math.max(last, m.optInt("n")); int i = m.optInt("i", -1);
        switch (m.optString("do")) {
            case "get": if (!on) p.st.sp.registerOnSharedPreferenceChangeListener(ear); on = true; last = m.optInt("n"); said = ""; all(); break;
            case "end": off(); break;
            case "show": if (i >= 0 && i < p.st.pages.length()) { if (p.asleep) p.act.wake(); if (p.pc == null && p.sheets.isEmpty()) { p.ck.full = false; if (p.tab != 0) p.go(0); p.ap.close(); p.pg.page(i); } } break;
            case "page": { JSONObject q = page(m.optJSONObject("p")); if (q == null || i < 0 || i >= p.st.pages.length()) { soon(); break; } try { p.st.pages.put(i, q); } catch (JSONException ignored) {} keep(); break; }
            case "pages": { JSONArray a = m.optJSONArray("l"), o = new JSONArray(); for (int k = 0; a != null && k < a.length() && k < 60; k++) { JSONObject q = page(a.optJSONObject(k)); if (q != null) o.put(q); } if (o.length() == 0) { soon(); break; } p.st.pages = o; keep(); p.pg.page(i >= 0 ? i : p.pg.page()); break; }
            case "set": set(m.optString("k"), m.opt("v")); break;
            case "progs": { JSONArray l = new JSONArray(); for (Object[] o : p.ap.every()) l.put(new JSONArray(Arrays.asList(o))); p.link.send(Store.o("t", "deck", "k", "progs", "l", l)); break; }
            case "prog": prog = m.optString("id"); said = ""; if (!prog.isEmpty()) { Apps.App a = p.ap.byId(prog); if (a != null) { p.ap.read(a); tell(a); } } break;
            case "mode": case "self": case "keep": case "hide": case "reset": { Apps.App a = p.ap.byId(m.optString("id")); if (a == null) break; String key = m.optString("key"); JSONObject k = m.optJSONObject("v"); switch (m.optString("do")) { case "mode": p.ap.mode(a, Math.max(0, Math.min(2, i))); break; case "self": p.ap.self(a, i == 1); break; case "hide": p.ap.hide(a, key, i == 1); break; case "reset": p.ap.reset(a); break; default: if (k != null) k = key(k); if (!key.isEmpty()) p.ap.keep(a, key, k); } p.kick(200); tell(a); break; }
            default:
        }
    }
    private void keep() { p.st.save(); p.act.wants(); p.kick(300); }

    // ---- only what fits is taken over ----
    private static JSONObject key(JSONObject k) {
        JSONObject o = Store.o("t", cut(k.optString("t"), 60), "i", cut(k.optString("i"), 600), "c", k.optInt("c", 0xFF38424F) | 0xFF000000); JSONArray a = k.optJSONArray("a"), n = new JSONArray(); try { for (String f : new String[]{"ot", "oi", "oc"}) if (k.optInt(f) == 1) o.put(f, 1); for (String f : new String[]{"id", "cb"}) if (k.has(f)) o.put(f, cut(k.optString(f), 200)); for (int i = 0; a != null && i < a.length() && n.length() < 40; i++) { JSONObject s = a.optJSONObject(i); if (s == null || !DO.contains(s.optString("k"))) continue; JSONObject q = Store.o("k", s.optString("k"), "v", cut(s.optString("v"), 4000)); for (String f : new String[]{"n", "e", "x"}) if (s.has(f)) q.put(f, cut(s.optString(f), 600)); n.put(q); } o.put("a", n); } catch (JSONException ignored) {} return o;
    }
    private static JSONObject page(JSONObject q) { if (q == null) return null; JSONObject m = q.optJSONObject("k"), k = new JSONObject(), o; String n = cut(q.optString("n").trim(), 24); if (n.isEmpty()) return null; for (Iterator<String> i = m == null ? Collections.<String>emptyList().iterator() : m.keys(); i.hasNext(); ) { String at = i.next(); JSONObject v = m.optJSONObject(at); if (v == null || !at.matches("\\d,\\d")) continue; try { k.put(at, key(v)); } catch (JSONException ignored) {} } o = Store.o("n", n.toUpperCase(Locale.ROOT), "k", k); if (!q.optString("x").isEmpty()) try { o.put("x", cut(q.optString("x"), 200)); } catch (JSONException ignored) {} return o; }
    private static String cut(String s, int n) { return s.length() > n ? s.substring(0, n) : s; }
    private void set(String k, Object v) {
        Object d = DEF.get(k); if (d == null || v == null) return; if (d instanceof Boolean) { boolean b = v instanceof Boolean ? (Boolean) v : v instanceof Number && ((Number) v).intValue() != 0; p.st.on(k, b, true); } else if (d instanceof String) { if (k.equals("grid") && GRID.contains(String.valueOf(v))) p.st.str(k, String.valueOf(v), true); }
        else if (v instanceof Number) { int n = ((Number) v).intValue(), hi; switch (k) { case "own": hi = 2; break; case "accent": hi = Settings.COL.length - 1; break; case "body": hi = Settings.BODY.length - 1; break; case "face": hi = Clock.FACE.length - 1; break; case "aodb": case "hot": hi = 100; break; case "speed": hi = 240; break; default: hi = 240; } if (k.equals("ckcol")) { for (int c : Clock.COL) if (c == n) p.st.num(k, n, true); p.act.wants(); p.kick(400); soon(); return; } if (k.equals("scrhz") && n != 30 && n != 60 && n != 90 && n != 120) return; p.st.num(k, Math.max(k.equals("speed") ? 40 : 0, Math.min(hi, n)), true); if (k.equals("accent")) p.st.on("follow", false, true); }
        if (k.equals("keep")) p.act.look(); if (k.equals("scrhz") && p.pc != null) p.pc.again(); if (k.equals("grid")) p.pg.page(p.pg.page()); p.act.wants(); p.kick(400); soon();
    }

    // ---- what the window gets ----
    private Object value(String k, Object d) { if (k.equals("scrhz")) return Screen.hz(p); if (k.equals("ck24")) return p.st.on(k, android.text.format.DateFormat.is24HourFormat(p.act)); return d instanceof Boolean ? (Object) p.st.on(k, (Boolean) d) : d instanceof Integer ? (Object) p.st.num(k, (Integer) d) : p.st.str(k, (String) d); }
    private void all() {
        if (!on || !p.link.up()) return; JSONObject s = new JSONObject(); try { for (Map.Entry<String, Object> e : DEF.entrySet()) s.put(e.getKey(), value(e.getKey(), e.getValue())); } catch (JSONException ignored) {} JSONArray dv = new JSONArray(); for (Device d : p.li.devs) dv.put(new JSONArray().put(d.tag()).put(d.name));
        p.link.send(Store.o("t", "deck", "k", "all", "n", last, "ver", Settings.VER, "page", p.pg.page(), "pages", p.st.pages, "set", s, "faces", new JSONArray(Arrays.asList(Clock.FACE)), "devs", dv, "max", p.act.maxHz(), "wide", Math.round((p.x1 - p.x0) / Math.max(1, Panel.Y1 - Panel.Y0) * 100)));
    }
    private void tell(Apps.App a) { if (!on || !prog.equals(a.id) || !p.link.up()) return; JSONArray l = new JSONArray(); for (Apps.Sec s : p.ap.list(a, true)) l.put(new JSONArray().put(s.n).put(new JSONArray(s.keys))); JSONObject o = Store.o("t", "deck", "k", "prog", "id", a.id, "name", a.name, "m", p.ap.mode(a), "self", p.ap.self(a) ? 1 : 0, "read", p.ap.reads(a) ? 1 : 0, "l", l); String t = o.toString(); if (t.equals(said)) return; said = t; p.link.send(o); }
    /** The PC has read the shortcuts set in this program. */
    void fresh(String id) { if (on && prog.equals(id)) { Apps.App a = p.ap.byId(id); if (a != null) tell(a); } }
}
