package app.deckhand;
import android.os.*; import org.json.*; import java.io.*; import java.net.*; import java.nio.charset.StandardCharsets; import java.text.Normalizer; import java.util.*;

/** The words of the song that plays. The phone asks lrclib.net, a free collection without accounts, and only while the big player is open. Title, artist, album and length go out, nothing else. Nothing is written to the phone's storage. */
final class Lyrics {
    static final String HOST = "https://lrclib.net"; static final int LOOK = 0, TIMED = 1, PLAIN = 2, NONE = 3, MUSIC = 4, OFFLINE = 5;
    static final class Song { volatile int st; double[] at; List<String> txt = new ArrayList<>(); long asked; float w; List<List<String>> rows; float[] y; }
    private final Panel p; private final Handler h = new Handler(Looper.getMainLooper()); private final LinkedHashMap<String, Song> kept = new LinkedHashMap<String, Song>(16, .75f, true) { @Override protected boolean removeEldestEntry(Map.Entry<String, Song> e) { return size() > 30; } };
    Lyrics(Panel p) { this.p = p; }

    /** The words of this song; asks for them the first time. */
    Song of(JSONObject m) {
        String ti = m.optString("ti").trim(), ar = m.optString("ar").trim(), al = m.optString("al").trim(); int du = (int) Math.round(m.optDouble("dur", 0)); String k = ti + "\n" + ar; Song s = kept.get(k); long t = SystemClock.uptimeMillis(); if (s != null && (s.st != OFFLINE || t - s.asked < 15000)) return s;
        Song n = new Song(); n.asked = t; kept.put(k, n); if (ti.isEmpty()) { n.st = NONE; return n; } h.postDelayed(() -> { if (p.d.med == null || !p.d.med.optString("ti").trim().equals(ti)) { kept.remove(k, n); return; } new Thread(() -> { fetch(n, ti, ar, al, du); h.post(() -> p.kick(400)); }, "lyrics").start(); }, 600); return n;       // songs that are skipped are not asked for
    }

    // ---- finding them ----
    private static final String EXTRA = "(?i)[\\(\\[\\{][^\\)\\]\\}]*\\b(official|video|audio|lyrics?|lyrical|visuali[sz]er|hd|hq|4k|8k|m/?v|explicit|clean|remaster(ed)?|feat\\.?|ft\\.?|with|prod\\.?|full song|version|color coded|live)\\b[^\\)\\]\\}]*[\\)\\]\\}]";
    /** The bare name: "Name (Official Video) [4K]" becomes "Name". */
    static String bare(String s) { String o = s.replaceAll(EXTRA, " ").replaceAll("(?i)\\s+(feat\\.?|ft\\.?)\\s.*$", "").replaceAll("(?i)\\s*[-|\u2013]\\s*(official.*|lyrics?|lyric video|audio|.*remaster(ed)?.*)$", "").replaceAll("\\s*\\|.*$", "").replaceAll("\\s{2,}", " ").trim(); return o.isEmpty() ? s : o; }
    static String band(String s) { String o = s.replaceAll("(?i)\\s*-\\s*topic$", "").replaceAll("(?i)\\s*(vevo|official|music)$", "").trim(); return o.isEmpty() ? s : o; }
    private static String low(String s) { return Normalizer.normalize(s, Normalizer.Form.NFKD).replaceAll("\\p{M}+", "").toLowerCase(Locale.ROOT).replaceAll("[^\\p{L}\\p{N}]+", " ").trim(); }
    /** The same song? The names must agree; a close length decides between several. -1: no. */
    private static double match(JSONObject o, String ti, String ar, int du) {
        String a = low(bare(o.optString("trackName"))), b = low(ti), c = low(o.optString("artistName")), d = low(ar); if (a.isEmpty() || b.isEmpty() || !a.equals(b) && !(" " + b + " ").contains(" " + a + " ") && !(" " + a + " ").contains(" " + b + " ")) return -1; boolean same = d.isEmpty() && a.equals(b); for (String w : d.split(" ")) if (w.length() > 1 && (" " + c + " ").contains(" " + w + " ")) same = true; if (!d.isEmpty() && (c.contains(d) || d.contains(c) && !c.isEmpty())) same = true; if (!same) return -1;
        double q = du > 0 && o.optDouble("duration", 0) > 0 ? Math.abs(o.optDouble("duration") - du) : 6; boolean timed = has(o, "syncedLyrics"); if (q > 25) return -1; return q + (a.equals(b) ? 0 : 4) + (timed ? 0 : 8) + (timed && q > 6 ? 10 : 0);
    }
    private static boolean has(JSONObject o, String k) { return !o.isNull(k) && !o.optString(k).trim().isEmpty(); }
    private void fetch(Song s, String ti, String ar, String al, int du) {
        try {
            String t = bare(ti), a = band(ar); JSONObject best = null; if (!al.isEmpty() && !a.isEmpty() && du > 0) { Object o = get("/api/get?track_name=" + e(ti) + "&artist_name=" + e(ar) + "&album_name=" + e(al) + "&duration=" + du); if (o instanceof JSONObject && (has((JSONObject) o, "syncedLyrics") || ((JSONObject) o).optBoolean("instrumental"))) best = (JSONObject) o; }
            if (best == null && !a.isEmpty()) best = pick(get("/api/search?track_name=" + e(t) + "&artist_name=" + e(a)), t, a, du);
            int c = t.indexOf(" - "); if (best == null && c > 0) { String l = t.substring(0, c).trim(), r = t.substring(c + 3).trim(); best = pick(get("/api/search?track_name=" + e(r) + "&artist_name=" + e(l)), r, l, du); if (best == null) best = pick(get("/api/search?track_name=" + e(l) + "&artist_name=" + e(r)), l, r, du); }       // a video called "Artist - Song"
            if (best == null) best = pick(get("/api/search?q=" + e((t + " " + a).trim())), t, a, du); take(s, best);
        } catch (IOException x) { s.st = OFFLINE; } catch (Exception x) { s.st = NONE; }
    }
    private static JSONObject pick(Object o, String ti, String ar, int du) { if (!(o instanceof JSONArray)) return null; JSONArray l = (JSONArray) o; JSONObject best = null; double q = 1e9; for (int i = 0; i < l.length(); i++) { JSONObject x = l.optJSONObject(i); if (x == null || !has(x, "syncedLyrics") && !has(x, "plainLyrics") && !x.optBoolean("instrumental")) continue; double v = match(x, ti, ar, du); if (v >= 0 && v < q) { q = v; best = x; } } return best; }
    private static String e(String s) throws IOException { return URLEncoder.encode(s, "UTF-8"); }
    /** Null when the collection does not know the song. */
    private static Object get(String path) throws Exception {
        HttpURLConnection c = (HttpURLConnection) new URL(HOST + path).openConnection(); c.setConnectTimeout(8000); c.setReadTimeout(12000); c.setInstanceFollowRedirects(false); c.setRequestProperty("User-Agent", "lyrics-viewer/1.0"); c.setRequestProperty("Accept", "application/json");
        try { int r = c.getResponseCode(); if (r == 404) return null; if (r != 200) throw new IOException("answer " + r); ByteArrayOutputStream o = new ByteArrayOutputStream(); byte[] b = new byte[8192]; try (InputStream i = c.getInputStream()) { int n; while ((n = i.read(b)) > 0) { o.write(b, 0, n); if (o.size() > 3 << 20) throw new IOException("too long"); } } return new JSONTokener(new String(o.toByteArray(), StandardCharsets.UTF_8)).nextValue(); } finally { c.disconnect(); }
    }
    private static void take(Song s, JSONObject o) {
        if (o == null) { s.st = NONE; return; } if (has(o, "syncedLyrics")) { TreeMap<Double, String> m = new TreeMap<>(); java.util.regex.Pattern tag = java.util.regex.Pattern.compile("\\[(\\d{1,3}):(\\d{1,2}(?:[.:]\\d{1,3})?)\\]"); for (String l : o.optString("syncedLyrics").split("\\r?\\n")) { java.util.regex.Matcher g = tag.matcher(l); List<Double> t = new ArrayList<>(); int end = 0; while (g.find() && g.start() == end) { t.add(Integer.parseInt(g.group(1)) * 60 + Double.parseDouble(g.group(2).replace(':', '.'))); end = g.end(); while (end < l.length() && l.charAt(end) == ' ') end++; } String w = l.substring(Math.min(end, l.length())).replaceAll("<\\d+:[\\d.]+>", "").trim(); for (double x : t) m.put(x, w); }
            if (m.size() > 1) { s.at = new double[m.size()]; int i = 0; for (Map.Entry<Double, String> q : m.entrySet()) { s.at[i++] = q.getKey(); s.txt.add(q.getValue()); } s.st = TIMED; return; } }
        if (has(o, "plainLyrics")) { s.txt.addAll(Arrays.asList(o.optString("plainLyrics").trim().split("\\r?\\n"))); s.st = PLAIN; return; } s.st = o.optBoolean("instrumental") ? MUSIC : NONE;
    }

    // ---- showing them ----
    private Song shown; private long byHand; private float to;
    /** Lines the words up in this space. With times, the line that is sung is bright and stays in the middle; a tap on a line jumps there. */
    void draw(Song s, float x, float y, float w, float hh) {
        float sz = 50, lh = 62, gap = 22; if (s.rows == null || s.w != w) { s.w = w; s.rows = new ArrayList<>(); s.y = new float[s.txt.size() + 1]; float cy = 0; for (int i = 0; i < s.txt.size(); i++) { String q = s.txt.get(i); s.y[i] = cy; List<String> r = q.isEmpty() ? Collections.singletonList(s.st == TIMED ? "\u266A" : "") : G.wrap(q, sz, G.bold, w - 24); s.rows.add(r); cy += q.isEmpty() && s.st == PLAIN ? 34 : r.size() * lh + gap; } s.y[s.txt.size()] = cy; }
        boolean timed = s.st == TIMED; double now = p.d.pos(); int on = -1; if (timed) { while (on + 1 < s.at.length && s.at[on + 1] <= now + .15) on++; if (p.d.playing() && on + 1 < s.at.length) p.kickAt((long) Math.max(16, Math.min(1000, (s.at[on + 1] - now - .15) * 1000))); }
        float head = timed ? hh * .36f : 6, all = head + s.y[s.txt.size()] + (timed ? hh * .55f : 20); Panel.Scroll c = p.keep("lyr"); if (shown != s) { shown = s; byHand = 0; c.off = c.vel = 0; if (timed) c.off = Math.max(0, line(s, Math.max(0, on), head, hh, lh)); } if (c.held || Math.abs(c.vel) > 12) byHand = p.now; if (timed && p.now - byHand > 3500) { to = Math.max(0, Math.min(all - hh, line(s, Math.max(0, on), head, hh, lh))); float d = to - c.off; if (Math.abs(d) > .8f) { c.off += d * (1 - (float) Math.exp(-7 * Math.min(.05f, (p.now - c.t) / 1000f))); c.vel = 0; p.kick(60); } else c.off = to; }
        c = p.scroll("lyr", x - 12, y, w + 24, hh, false, all, 0); for (int i = 0; i < s.txt.size(); i++) { float ly = y + head + s.y[i], lb = ly + s.rows.get(i).size() * lh; if (lb - c.off < y || ly - c.off > y + hh) continue; float mid = (ly + lb) / 2 - c.off - y, f = Math.max(0, Math.min(1, Math.min(mid / 90, (hh - mid) / 110))); float lit = timed ? p.ease("ly" + i, i == on ? 1 : 0, 11) : .8f; int col = timed ? G.al(0xFFFFFFFF, f * (i < on ? .34f : .5f) + f * (i < on ? .66f : .5f) * lit) : G.al(0xFFFFFFFF, f * .86f); int n = 0; for (String r : s.rows.get(i)) G.text(r, x, ly + lh / 2 + n++ * lh, sz, col, -1, G.bold);
            if (timed && p.d.med != null && p.d.med.optInt("seek") == 1) { double t = s.at[i]; p.zone(x - 12, ly - gap / 2, w + 24, lb - ly + gap, "ln" + i, () -> { byHand = 0; p.link.send(Store.o("t", "med", "a", "seek", "v", t)); try { p.d.med.put("pos", t); p.d.medAt = System.currentTimeMillis(); } catch (JSONException ignored) {} p.kick(300); }); } }
        p.endScroll();
    }
    private static float line(Song s, int i, float head, float hh, float lh) { return head + s.y[i] + s.rows.get(i).size() * lh / 2 - hh * .4f; }
}
