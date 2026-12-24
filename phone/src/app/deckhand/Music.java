package app.deckhand;
import android.graphics.*; import android.os.SystemClock; import org.json.*;

/** What makes the music plate live: the blurred cover behind it, its colour, and the wave on the progress bar. */
final class Music {
    private final Panel p; Music(Panel p) { this.p = p; }
    // ---- the cover ----
    static final class Look { Bitmap soft; int col; }
    private Look look, old; private long since;
    /** Makes the soft picture and finds the strongest colour. Small on purpose: it is stretched over the whole plate. Not on the drawing thread. */
    static Look look(Bitmap b) {
        if (b == null) return null; int n = 64; int side = Math.min(b.getWidth(), b.getHeight()); if (side < 8) return null; Bitmap q = Bitmap.createBitmap(b, (b.getWidth() - side) / 2, (b.getHeight() - side) / 2, side, side), m = Bitmap.createScaledBitmap(Bitmap.createScaledBitmap(q, 128, 128, true), n, n, true); int[] a = new int[n * n], t = new int[n * n]; m.getPixels(a, 0, n, 0, 0, n, n); Look o = new Look();
        float[] w = new float[24], hs = new float[24], ss = new float[24], hsv = new float[3]; for (int c : a) { Color.colorToHSV(c, hsv); float g = hsv[1] * hsv[1] * hsv[2]; int i = (int) (hsv[0] / 15) % 24; w[i] += g; hs[i] += hsv[0] * g; ss[i] += hsv[1] * g; } int best = 0; float sum = 0; for (int i = 0; i < 24; i++) { sum += w[i]; if (w[i] > w[best]) best = i; } o.col = sum < n * n * .03f ? 0 : Color.HSVToColor(new float[]{hs[best] / w[best], Math.max(.42f, Math.min(.85f, ss[best] / w[best])), 1});
        for (int k = 0; k < 3; k++) { box(a, t, n, 5); box(t, a, n, 5); } for (int i = 0; i < a.length; i++) { Color.colorToHSV(a[i], hsv); hsv[1] = Math.min(1, hsv[1] * 1.35f); hsv[2] = Math.min(1, hsv[2] * 1.1f); a[i] = Color.HSVToColor(hsv); } o.soft = Bitmap.createBitmap(a, n, n, Bitmap.Config.ARGB_8888); return o;
    }
    private static void box(int[] a, int[] o, int n, int r) {               // blurs the rows and turns the picture, so that two calls blur both ways
        int d = 2 * r + 1; for (int y = 0; y < n; y++) { int R = 0, G = 0, B = 0; for (int i = -r; i <= r; i++) { int c = a[y * n + Math.max(0, Math.min(n - 1, i))]; R += c >> 16 & 255; G += c >> 8 & 255; B += c & 255; } for (int x = 0; x < n; x++) { o[x * n + y] = 0xFF000000 | R / d << 16 | G / d << 8 | B / d; int c = a[y * n + Math.min(n - 1, x + r + 1)], e = a[y * n + Math.max(0, x - r)]; R += (c >> 16 & 255) - (e >> 16 & 255); G += (c >> 8 & 255) - (e >> 8 & 255); B += (c & 255) - (e & 255); } }
    }
    void cover(Look n) { if (n == null && look == null) return; old = look; look = n; since = SystemClock.uptimeMillis(); p.kick(900); }
    int color() { Look l = look; return l == null || l.col == 0 ? G.accent : l.col; }
    /** Fills a plate with the soft cover. It drifts slowly while music plays, and a new cover fades in. */
    void back(float x, float y, float w, float h, float rad) {
        float f = Math.min(1, (SystemClock.uptimeMillis() - since) / 800f); if (look == null && (old == null || f >= 1)) return; if (old != null && f < 1) soft(old.soft, x, y, w, h, rad, look == null ? 1 - f : 1); if (look != null) soft(look.soft, x, y, w, h, rad, old == null ? f : f * f * (3 - 2 * f)); float d = look == null ? 1 - f : old == null ? f : 1;
        G.grad(x, y, w, h, rad, G.al(0x4A05070A, d), G.al(0xB805070A, d)); G.edge(x, y, w, h, rad, 2, G.al(0x40FFFFFF, d));
    }
    private void soft(Bitmap b, float x, float y, float w, float h, float rad, float a) { double t = p.d.playing() && p.st.on("liquid", true) ? p.now / 1000.0 : 0; float z = 1.25f; BitmapShader s = new BitmapShader(b, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP); float k = Math.max(w, h) / b.getWidth() * z; Matrix m = new Matrix(); m.setScale(k, k); float rx = b.getWidth() * k - w, ry = b.getHeight() * k - h; m.postTranslate(x - rx * (.5f + .45f * (float) Math.sin(t * .13)), y - ry * (.5f + .45f * (float) Math.sin(t * .17 + 1))); s.setLocalMatrix(m); Path o = new Path(); o.addRoundRect(x, y, x + w, y + h, rad, rad, Path.Direction.CW); G.shade(o, s, a); }

    // ---- the wave: how loud the music was in the last seconds, newest at the knob ----
    private final float[] lv = new float[160]; private final long[] at = new long[160]; private int head, count; private float hi = .1f, lo; private final Path wp = new Path();
    void level(float v) { v = Math.max(0, Math.min(1, v)); v = (float) Math.sqrt(v); hi = Math.max(v, hi - (hi - v) * .012f); lo = Math.min(v, lo + (v - lo) * .02f); float g = hi - lo < .06f ? .5f : (v - lo) / (hi - lo); lv[head] = v < .01f ? 0 : .22f + .78f * g * g; at[head] = SystemClock.uptimeMillis(); head = (head + 1) % lv.length; if (count < lv.length) count++; }
    private float heard(float age) {                                             // smoothed over a quarter of a second, so the wave flows
        long t = SystemClock.uptimeMillis() - (long) age; float s = 0, w = 0; for (int i = 0; i < count; i++) { int q = (head - 1 - i + 2 * lv.length) % lv.length; float d = (at[q] - t) / 105f; if (d < -2.6f) break; if (d > 2.6f) continue; float g = (float) Math.exp(-d * d); s += lv[q] * g; w += g; } return w < .05f ? 0 : Math.min(1.15f, 1.35f * s / Math.max(w, .8f));
    }
    /** The played part of the bar with the wave on it. x..k is what was played, k the knob. */
    void wave(float x, float k, float end, float y, float h, boolean live) {
        int c = color(); float len = k - x, on = p.ease("wave", live ? 1 : 0, 3); G.fill(x, y - 3, end - x, 6, 3, 0x50FFFFFF);
        if (on > .02f && len > 24) { if (live) p.kickAt(33); double t = p.now / 1000.0; for (int l = 0; l < 2; l++) { wp.rewind(); wp.moveTo(x, y); float st = Math.max(6, len / 90), up = h * (l == 0 ? 1 : .72f) * on * Math.min(1, len / 170); for (float q = x; q < k; q += st) wp.lineTo(q, y - tall(q, x, k, l, t) * up); wp.lineTo(k, y - tall(k, x, k, l, t) * up); wp.lineTo(k, y); wp.close(); G.path(wp, G.al(l == 0 ? c : G.mix(c, 0xFFFFFFFF, .45f), l == 0 ? .5f : .95f), G.al(c, l == 0 ? .25f : .75f), y - h * on, y); } }
        if (len > 2) G.fill(x, y - 3.5f, len, 7, 3.5f, G.mix(c, 0xFFFFFFFF, .35f)); G.glow(k, y, 34, G.al(c, .75f)); G.dot(k, y, 12, 0xFFFFFFFF);
    }
    private float tall(float q, float x, float k, int l, double t) { float a = Math.min(1, (q - x) / 90), b = Math.min(1, (k - q) / 46), e = a * a * (3 - 2 * a) * b * (2 - b); return e <= 0 ? 0 : e * heard((k - q) / .16f + (l == 0 ? 160 : 0)) * (.86f + .14f * (float) Math.sin(q / 38 - t * (l == 0 ? 3.1 : 4.3))); }

    /** The player over the whole screen: a good thing to have standing on the desk. */
    static final class Big extends Sheet {
        void body(float x, float y, float w, float h) {}
        @Override void frame() {
            float W = G.W, H = G.H, k = Math.min(1, (p.now - born) / 260f); if (k < 1) p.kick(60); JSONObject m = p.d.med; boolean on = m != null && m.optInt("on") == 1; G.fill(-20, 0, W + 40, H, 0, 0xFF07090C); p.mu.back(-20, 0, W + 40, H, 0); p.zone(-20, 0, W + 40, H, "big", null); float pad = Math.max(90, Math.max(p.insL, p.insR) / p.scale + 40);
            G.text(Clock.now(p), pad, 74, 48, 0xE0FFFFFF, -1, G.cond); p.btn(W - pad - 78, 36, 78, 72, "close", null, "bigx", p::closeSheet); if (!on) { G.icon("music_note", W / 2, H / 2 - 60, 200, 0x40FFFFFF); G.text("Nothing is playing on the PC", W / 2, H / 2 + 100, 48, 0xB0FFFFFF, 0, G.bold); return; }
            float S = Math.min(H * .66f, W * .34f), s = S * (.94f + .06f * k), cx = pad + S / 2, cy = H * .5f + 24, rx = pad + S + 84, rw = W - pad - rx; Lyrics.Song ly = p.st.on("lyrics", true) ? p.ly.of(m) : null; boolean words = ly != null && (ly.st == Lyrics.TIMED || ly.st == Lyrics.PLAIN); float by = Math.min(H - 146, cy + S / 2 - 62), sy = by - 58; if (p.d.art != null) { G.glow(cx, cy + 40, s * .82f, 0xA0000000); G.image(p.d.art, cx - s / 2, cy - s / 2, s, s, 26, 1); G.edge(cx - s / 2, cy - s / 2, s, s, 26, 2, 0x40FFFFFF); } else { G.grad(cx - s / 2, cy - s / 2, s, s, 26, 0xFF20262E, 0xFF14181D); G.icon("music_note", cx, cy, s * .5f, 0xFF4B5563); }
            String ti = m.optString("ti"), al = m.optString("al"), who = m.optString("ar") + (al.isEmpty() ? "" : "  \u00B7  " + al); if (ti.isEmpty()) ti = "Untitled"; float room = rw - 110, y = 150; if (words) { float ts = Math.max(48, Math.min(66, 66 * room / Math.max(1, G.tw(ti, 66, G.bold)))); G.text(G.fit(ti, ts, G.bold, room), rx, y, ts, 0xFFFFFFFF, -1, G.bold); G.text(G.fit(who, 38, G.reg, rw), rx, y + 62, 38, 0xC8FFFFFF, -1, G.reg); p.ly.draw(ly, rx, y + 108, rw, sy - 96 - y - 108); } else { java.util.List<String> l = G.wrap(ti, 76, G.bold, rw); y = cy - S / 2 + 70; for (int i = 0; i < Math.min(2, l.size()); i++, y += 92) G.text(G.fit(i == 1 && l.size() > 2 ? l.get(1) + " " + l.get(2) : l.get(i), 76, G.bold, rw), rx, y, 76, 0xFFFFFFFF, -1, G.bold); G.text(G.fit(who, 44, G.reg, rw), rx, y - 6, 44, 0xC8FFFFFF, -1, G.reg); if (ly != null) G.text(ly.st == Lyrics.LOOK ? "Looking for the lyrics\u2026" : ly.st == Lyrics.MUSIC ? "This song has no words" : ly.st == Lyrics.OFFLINE ? "The lyrics can't be fetched right now" : "No lyrics found for this song", rx, y + 66, 32, 0x80FFFFFF, -1, G.reg); }
            p.pg.line(m, rx, rw, sy, words ? 84 : 130, 38, 0xD2FFFFFF, "big"); String[] ic = {"skip_previous", p.d.playing() ? "pause" : "play_arrow", "skip_next"}, ac = {"prev", "toggle", "next"}; for (int i = 0; i < 3; i++) { String a = ac[i]; p.btn(rx + i * 178, by, 164, 108, ic[i], null, "big" + a, i == 1 && p.d.playing(), () -> p.link.send(Store.o("t", "med", "a", a))); } if (rw > 1000) p.pg.volume0(rx + 560, by, rw - 560, 108);
        }
    }
}
