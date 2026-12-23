package app.deckhand;
import android.graphics.*; import org.json.JSONObject; import java.text.SimpleDateFormat; import java.util.*;

/** The clock page, the full-screen clock and the always-on display. All three use the same faces. */
final class Clock {
    static final String[] FACE = {"LCD", "Dots", "Bold", "Thin", "Duo", "Flip", "Dial", "Edge", "Words", "Cockpit"}; private static final int LCD = 0, DOTS = 1, BOLD = 2, THIN = 3, DUO = 4, FLIP = 5, DIAL = 6, EDGE = 7, WORDS = 8, COCKPIT = 9;
    static final int[] COL = {0, 0xFFFF5A36, 0xFFF2F5FA, 0xFFFFC21A, 0xFF35E07A, 0xFF2FD8E8, 0xFF4C8DFF, 0xFFA678FF, 0xFFFF5CA8, 0xFFFF3524};
    final Panel p; boolean full; private int hh, mm, ss, ink, soft, dim; private long ms, thumbsAt = -1; private int thumbInk; private boolean h24, sec, date, info, night, small; private final Bitmap[] thumbs = new Bitmap[FACE.length]; private int seen = -1; private float sx0, sy0; private long swipeAt; private int swipeDir;
    Clock(Panel p) { this.p = p; }
    int face() { return Math.max(0, Math.min(FACE.length - 1, p.st.num("face", 0))); }
    void face(int f, int dir) { p.st.num("face", (f + FACE.length) % FACE.length, true); swipeAt = p.now; swipeDir = dir; p.buzz(1); p.act.wants(); p.kick(400); }
    boolean info() { return p.st.on("ckinfo", true) || face() == COCKPIT; }

    private void read(boolean atNight) {
        Calendar c = Calendar.getInstance(); ms = c.getTimeInMillis(); hh = c.get(Calendar.HOUR_OF_DAY); mm = c.get(Calendar.MINUTE); ss = c.get(Calendar.SECOND); night = atNight; small = false; h24 = p.st.on("ck24", android.text.format.DateFormat.is24HourFormat(p.act)); sec = !night && p.st.on("cksec", true); date = p.st.on("ckdate", true); info = p.st.on("ckinfo", true);
        int k = p.st.num("ckcol", 0); ink = k != 0 ? k : p.li.fx.equals("off") || G.lum(p.li.shown()) < .1f ? 0xFFFF5A36 : G.lift(p.li.shown()); soft = 0xFFF0F3F8; dim = G.DIM; if (night) { ink = G.mix(ink, 0xFF000000, .28f); soft = 0xFFA3ABB7; dim = 0xFF6B7480; }
    }
    /** How long the picture stays right, in milliseconds. */
    long next(boolean atNight) { long t = System.currentTimeMillis(); boolean s = !atNight && (p.st.on("cksec", true) || face() == COCKPIT); return s ? 1002 - t % 1000 : 60005 - t % 60000; }
    private String hour(int h) { return h24 ? two(h) : String.valueOf(h % 12 == 0 ? 12 : h % 12); }
    /** The time as it is written everywhere in the app. */
    static String now(Panel p) { return new SimpleDateFormat(p.st.on("ck24", android.text.format.DateFormat.is24HourFormat(p.act)) ? "HH:mm" : "h:mm", Locale.US).format(new Date()); }
    private static String two(int v) { return (v < 10 ? "0" : "") + v; }

    // ================= the page =================
    void page() {
        float X = p.x0, Y = Panel.Y0, cw = p.x1 - p.x0, H = Panel.Y1 - Y, rw = Math.min(570, cw * .31f), lw = cw - rw - 32, th = 148, bh = H - th - 18; read(false); G.well(X, Y + 4, lw, bh, 26); if (!info || !p.link.up()) p.kickAt(next(false));
        p.zone(X, Y, lw, bh, "clock", null).drag(this::swipe); G.c.save(); G.c.clipRect(X + 4, Y + 8, X + lw - 4, Y + bh); slide(lw); face(face(), X + 40, Y + 34, lw - 80, bh - 60); G.c.restore();
        thumbs(); float tw = 216, ty = Y + bh + 22; p.scroll("faces", X - 4, ty - 6, lw + 8, th + 4, true, FACE.length * (tw + 14) - 6, 0); if (seen != face()) { Panel.Scroll s = p.scr("faces"); seen = face(); s.off = Math.max(0, Math.min(s.max, seen * (tw + 14) - lw / 2 + tw / 2)); s.vel = 0; p.kick(100); } for (int i = 0; i < FACE.length; i++) { int j = i; float x = X + i * (tw + 14); boolean on = i == face(); G.fill(x, ty, tw, 96, 14, 0xFF07090C); G.image(thumbs[i], x + 8, ty + 8, tw - 16, 80, 0, on ? 1 : .72f); G.edge(x, ty, tw, 96, 14, on ? 5 : 2, on ? G.accent : 0xFF2B323C); G.text(FACE[i], x + tw / 2, ty + 116, 28, on ? G.TXT : G.DIM, 0, G.bold); p.zone(x, ty - 4, tw, 146, "face" + i, () -> face(j, j > face() ? 1 : -1)); } p.endScroll();
        float x = p.x1 - rw, y = Y + 2; p.btn(x, y, rw, 92, "fullscreen", "FULL SCREEN", "ckfull", true, () -> { full = true; p.act.wants(); p.kick(300); }); y += 108;
        String[][] t = {{"ck24", "24 hours"}, {"cksec", "Seconds"}, {"ckdate", "Date"}, {"ckinfo", "PC heat and music"}}; for (String[] q : t) { boolean on = q[0].equals("ck24") ? h24 : p.st.on(q[0], true); G.text(G.fit(q[1], 35, G.reg, rw - 130), x + 4, y + 33, 35, G.TXT, -1, G.reg); p.toggle(x + rw - 114, y + 6, on, q[0], () -> { p.st.on(q[0], !on, true); thumbsAt = -1; p.act.wants(); }); y += 70; }
        y += 26; G.text("COLOUR", x + 4, y, 29, G.DIM, -1, G.wide); y += 26; float g = 10, sw = (rw - 4 * g) / 5; int now = p.st.num("ckcol", 0); for (int i = 0; i < COL.length; i++) { int c = COL[i]; float sx = x + i % 5 * (sw + g), sy = y + i / 5 * 66; if (c == now) G.edge(sx - 4, sy - 4, sw + 8, 64, 15, 4, 0xFFFFFFFF); if (c == 0) { G.fill(sx, sy, sw, 56, 12, 0xFF20262E); G.icon("lightbulb", sx + sw / 2, sy + 28, 42, G.lift(p.li.shown())); } else G.grad(sx, sy, sw, 56, 12, G.mix(c, 0xFFFFFFFF, .15f), G.mix(c, 0xFF000000, .25f)); p.zone(sx - 4, sy - 4, sw + 8, 64, "ckc" + i, () -> { p.st.num("ckcol", c, true); if (c == 0) p.say("The clock takes the colour of your lights", false); }); }
        y += 164; G.text(G.fit("ALWAYS-ON CLOCK AFTER", 29, G.wide, rw - 8), x + 4, y, 29, G.DIM, -1, G.wide); y += 24; int[] mi = {0, 1, 5, 15}; float bw = (rw - 30) / 4; int ao = p.st.num("aod", 0); for (int i = 0; i < 4; i++) { int v = mi[i]; p.btn(x + i * (bw + 10), y, bw, 74, null, v == 0 ? "Off" : v + " min", "ao" + i, ao == v, () -> { p.st.num("aod", v, true); p.say(v == 0 ? "The clock only comes up when the PC is off" : "After " + v + " min without a touch the clock takes over", false); }); }
        y += 116; G.icon("brightness_low", x + 24, y, 40, G.DIM); G.icon("brightness_high", x + rw - 24, y, 40, G.DIM); p.pg.hslide(x + 76, y, rw - 152, p.st.num("aodb", 20) / 100f, "aodb", (v, fin) -> p.st.num("aodb", Math.round(v * 100), true));
    }
    /** Small pictures of all faces. Drawn once a minute and kept. */
    private void thumbs() {
        if (thumbsAt == ms / 60000 && thumbInk == ink) return; thumbsAt = ms / 60000; thumbInk = ink; Canvas o = G.c; int z = p.mark(); boolean a = sec, b = date, d = info; sec = date = info = false; small = true;
        for (int i = 0; i < FACE.length; i++) { if (thumbs[i] == null) thumbs[i] = Bitmap.createBitmap(400, 160, Bitmap.Config.ARGB_8888); else thumbs[i].eraseColor(0); G.c = new Canvas(thumbs[i]); G.c.scale(.4f, .4f); face(i, 10, 10, 980, 380); } G.c = o; p.unmark(z); sec = a; date = b; info = d; small = false;
    }
    private void swipe(int ph, float x, float y, int f) { if (ph == 0) { sx0 = x; sy0 = y; } if (ph == 2) { float d = x - sx0; if (Math.abs(d) > 120 && Math.abs(d) > Math.abs(y - sy0)) face(face() + (d < 0 ? 1 : -1), d < 0 ? 1 : -1); else if (Math.hypot(d, y - sy0) < 40) { full = !full; p.buzz(1); p.act.wants(); p.kick(300); } } }
    private void slide(float w) { float k = (p.now - swipeAt) / 1000f; if (k < .45f && swipeAt > 0) { G.c.translate((float) (swipeDir * w * .35 * Math.exp(-k * 13)), 0); p.kick(60); } }

    /** The clock alone, on black. At night it is dim, keeps still and moves a little every minute, so nothing burns into the screen. */
    void screen(boolean atNight, float left, float right) {
        read(atNight); long m = ms / 60000; float sx = (float) Math.sin(m * .7) * (night ? 34 : 14), sy = (float) Math.cos(m * 1.13) * (night ? 22 : 8), in = night ? 90 : 44; p.zone(-20, 0, G.W + 40, G.H, "clock", null).drag(this::swipe); G.c.save(); G.c.translate(sx, sy); slide(G.W); face(face(), left + in, in + 6, right - left - in * 2, G.H - in * 2 - 12); G.c.restore();
    }

    // ================= the faces =================
    private void face(int f, float x, float y, float w, float h) {
        float fs = Math.max(26, Math.min(night ? 38 : 46, h * .062f)), cx = x + w / 2; if (f == COCKPIT && !night && !small) { cockpit(x, y, w, h); return; } if (f == EDGE) { edge(x, y, w, h); x += w * .06f; w *= .88f; y += h * .11f; h *= .78f; } if (f == DIAL) { dialFace(x, y, w, h, fs); return; }
        String line = dateLine(); int n = (line.isEmpty() ? 0 : 1) + (info ? 1 : 0); float ah = h - (n == 0 ? 0 : n * fs * 1.5f + fs * .5f), cy = y + ah / 2, ly = y + ah + fs * 1.1f; if (!line.isEmpty()) { G.text(G.fit(line, fs, G.bold, w), cx, ly, fs, dim, 0, G.bold); ly += fs * 1.5f; } if (info) info(cx, ly, fs * .92f, w, 0);
        String H = hour(hh), M = two(mm), S = two(ss);
        switch (f) {
            case DOTS: dots(H, M, x, y, w, ah); break;
            case BOLD: row(cx, cy, w, ah * .96f, new String[]{H, ":", M, sec ? " " + S : ""}, new Typeface[]{G.black, G.black, G.black, G.cond}, new int[]{soft, ink, soft, ink}, new float[]{1, 1, 1, .42f}); break;
            case THIN: row(cx, cy, w, ah * .92f, new String[]{H, ":", M, sec ? " " + S : ""}, new Typeface[]{G.thin, G.thin, G.thin, G.thin}, new int[]{ink, dim, ink, soft}, new float[]{1, 1, 1, .4f}); break;
            case DUO: row(cx, cy, w, ah, new String[]{H, M, sec ? " " + S : ""}, new Typeface[]{G.black, G.thin, G.cond}, new int[]{ink, soft, dim}, new float[]{1, 1, .3f}); break;
            case EDGE: row(cx, cy, w, ah * .86f, new String[]{H, ":", M}, new Typeface[]{G.wide, G.wide, G.wide}, new int[]{soft, ink, soft}, new float[]{1, 1, 1}); break;
            case FLIP: flip(H, M, S, x, y, w, ah); break;
            case WORDS: { String[] q = words(); float lh = ah / 3.1f; row(cx, y + lh * .62f, w, lh * 1.05f, new String[]{q[0]}, new Typeface[]{G.black}, new int[]{ink}, new float[]{1}); row(cx, y + lh * 1.78f, w, lh * 1.05f, new String[]{q[1]}, new Typeface[]{G.black}, new int[]{soft}, new float[]{1}); G.text(q[2], cx, y + lh * 2.72f, Math.min(lh * .42f, 76), dim, 0, G.reg); break; }
            default: { String T = H + ":" + M; float u = G.segW(T, 1) + (sec ? .16f + G.segW("00", .46f) : 0), s = Math.min(w * .97f / (u + .08f), ah * .9f), sx = cx - u * s / 2; G.seg(T, sx, cy, s, ink, -1); if (sec) G.seg(S, sx + G.segW(T, s) + s * .16f, cy + s * .27f, s * .46f, G.mix(ink, 0xFFFFFFFF, .3f), -1); }
        }
    }
    private String dateLine() { StringBuilder b = new StringBuilder(); if (small) return ""; if (date) b.append(new SimpleDateFormat("EEEE d MMMM", Locale.US).format(new Date(ms)).toUpperCase(Locale.ROOT)); if (!h24 && !(face() == WORDS)) b.append(b.length() > 0 ? "   " : "").append(hh < 12 ? "AM" : "PM"); if ((night || full) && date && p.act.battery >= 0) b.append("   PHONE ").append(p.act.battery).append('%'); return b.toString(); }
    /** One line: temperatures and the song. */
    private void info(float x, float y, float sz, float max, int al) {
        float g = p.d.now("gt"), c = p.d.now("ct"); String a = !p.link.up() ? "PC not connected" : (Float.isNaN(g) ? "" : "GPU " + Data.n0(g) + "\u00B0   ") + (Float.isNaN(c) ? "" : "CPU " + Data.n0(c) + "\u00B0"), s = ""; JSONObject m = p.d.med; if (p.link.up() && p.d.playing()) { s = m.optString("ti"); String r = m.optString("ar"); if (!r.isEmpty()) s += " \u2013 " + r; } a = a.trim(); float aw = a.isEmpty() ? 0 : G.tw(a, sz, G.bold), gap = a.isEmpty() || s.isEmpty() ? 0 : sz * 1.1f, iw = s.isEmpty() ? 0 : sz * 1.35f; s = s.isEmpty() ? "" : G.fit(s, sz, G.reg, max - aw - gap - iw); float sw = s.isEmpty() ? 0 : G.tw(s, sz, G.reg), t = aw + gap + iw + sw, l = al < 0 ? x : al > 0 ? x - t : x - t / 2; if (!a.isEmpty()) G.text(a, l, y, sz, dim, -1, G.bold); if (!s.isEmpty()) { G.icon("music_note", l + aw + gap + sz * .5f, y, sz * 1.15f, ink); G.text(s, l + aw + gap + iw, y, sz, dim, -1, G.reg); }
    }
    /** Pieces of text side by side on one line, as large as the box allows. */
    private void row(float cx, float cy, float w, float h, String[] t, Typeface[] f, int[] c, float[] k) { float u = 0; for (int i = 0; i < t.length; i++) if (!t[i].isEmpty()) u += G.tw(t[i], 100 * k[i], f[i]); float s = Math.min(w / u * 100, h / .72f), x = cx - u * s / 200, base = cy + s * .355f; for (int i = 0; i < t.length; i++) { if (t[i].isEmpty()) continue; float z = s * k[i]; G.text(t[i], x, base - z * .355f - (t[i].equals(":") ? z * .085f : 0), z, c[i], -1, f[i]); x += G.tw(t[i], z, f[i]); } }

    private static final int[][] DOT = {{14, 17, 19, 21, 25, 17, 14}, {4, 12, 4, 4, 4, 4, 14}, {14, 17, 1, 2, 4, 8, 31}, {31, 2, 4, 2, 1, 17, 14}, {2, 6, 10, 18, 31, 2, 2}, {31, 16, 30, 1, 1, 17, 14}, {6, 8, 16, 30, 17, 17, 14}, {31, 1, 2, 4, 8, 8, 8}, {14, 17, 17, 14, 17, 17, 14}, {14, 17, 17, 15, 1, 2, 12}};
    private void dots(String H, String M, float x, float y, float w, float h) {
        String t = H + ":" + M; int need = 0; for (char c : t.toCharArray()) need += c == ':' ? 2 : 6; need--; float s = Math.min(w / (need + 2), h / (sec ? 11 : 9)); int cols = Math.max(need + 2, Math.min(60, (int) (w / s))), rows = Math.max(9, Math.min(sec ? 13 : 12, (int) (h / s))), c0 = (cols - need) / 2, r0 = (rows - 7 - (sec ? 2 : 0)) / 2; float gx = x + (w - cols * s) / 2, gy = y + (h - rows * s) / 2, r = s * .4f; boolean[][] on = new boolean[rows][cols]; int c = c0;
        for (char ch : t.toCharArray()) { if (ch == ':') { on[r0 + 2][c] = on[r0 + 4][c] = true; c += 2; continue; } int[] d = DOT[ch - '0']; for (int i = 0; i < 7; i++) for (int j = 0; j < 5; j++) if ((d[i] >> 4 - j & 1) == 1) on[r0 + i][c + j] = true; c += 6; } if (sec) { int k = Math.round((need) * (ss + 1) / 60f); for (int j = 0; j < k; j++) on[r0 + 8][c0 + j] = true; }
        int off = night ? 0xFF0C0E11 : 0xFF161A20; for (int i = 0; i < rows; i++) for (int j = 0; j < cols; j++) { float px = gx + (j + .5f) * s, py = gy + (i + .5f) * s; if (on[i][j]) { if (!night && !small) G.fill(px - s / 2, py - s / 2, s, s, s * .42f, G.al(ink, .2f)); G.dot(px, py, r, sec && i == r0 + 8 ? G.mix(ink, 0xFF000000, .35f) : ink); } else G.dot(px, py, r * .8f, off); }
    }
    private void flip(String H, String M, String S, float x, float y, float w, float h) {
        long t = ms % 1000; float a = night || small ? 1 : Math.min(1, t / 420f); int n = sec ? 3 : 2; float g = w * .028f, cw = (w - g * (n - 1)) / n, ch = Math.min(h * .97f, cw * 1.02f); cw = Math.min(cw, ch * 1.32f); float sx = x + (w - cw * n - g * (n - 1)) / 2, sy = y + (h - ch) / 2; boolean nm = ss == 0, nh = nm && mm == 0; if (sec && a < 1 || nm && a < 1) p.kick(40); card(hour((hh + 23) % 24), H, nh ? a : 1, sx, sy, cw, ch, soft); card(two((mm + 59) % 60), M, nm ? a : 1, sx + cw + g, sy, cw, ch, soft); if (sec) card(two((ss + 59) % 60), S, a, sx + 2 * (cw + g), sy, cw, ch, ink);
    }
    private void card(String old, String now, float k, float x, float y, float w, float h, int col) {
        float r = h * .07f, my = y + h / 2; if (k >= 1) { half(now, x, y, w, h, r, col, true, 1); half(now, x, y, w, h, r, col, false, 1); } else { half(now, x, y, w, h, r, col, true, 1); half(old, x, y, w, h, r, col, false, 1); if (k < .5f) half(old, x, y, w, h, r, col, true, 1 - 2 * k); else half(now, x, y, w, h, r, col, false, 2 * k - 1); }
        G.fill(x, my - h * .006f, w, h * .012f, 0, 0xFF000000); if (!night) { G.fill(x - w * .008f, my - h * .05f, w * .026f, h * .1f, 3, 0xFF3A424D); G.fill(x + w - w * .018f, my - h * .05f, w * .026f, h * .1f, 3, 0xFF3A424D); }
    }
    private void half(String t, float x, float y, float w, float h, float r, int col, boolean top, float sc) { float my = y + h / 2, z = Math.min(h * 1.06f, w * .9f / G.tw("00", 100, G.cond) * 100); G.c.save(); G.c.scale(1, Math.max(.001f, sc), x, my); G.c.clipRect(x, top ? y : my, x + w, top ? my : y + h); G.grad(x, y, w, h, r, night ? 0xFF14171B : 0xFF343B45, night ? 0xFF0C0E11 : 0xFF14181D); G.text(t, x + w / 2, my, z, G.mix(col, 0xFF000000, sc < 1 ? (1 - sc) * .5f : 0), 0, G.cond); if (top && !night) G.grad(x, y, w, h * .5f, r, 0x18FFFFFF, 0x00FFFFFF); G.c.restore(); }

    private Path track; private String trackKey = ""; private final Path[] bits = new Path[60];
    /** Sixty lights run around the edge, one for every second (or minute). */
    private void edge(float x, float y, float w, float h) {
        String k = x + "," + y + "," + w + "," + h; if (!k.equals(trackKey)) { trackKey = k; float i = 12, r = h * .2f, l = x + i, t = y + i, R = x + w - i, b = y + h - i, m = x + w / 2; track = new Path(); track.moveTo(m, t); track.lineTo(R - r, t); track.arcTo(R - 2 * r, t, R, t + 2 * r, 270, 90, false); track.lineTo(R, b - r); track.arcTo(R - 2 * r, b - 2 * r, R, b, 0, 90, false); track.lineTo(l + r, b); track.arcTo(l, b - 2 * r, l + 2 * r, b, 90, 90, false); track.lineTo(l, t + r); track.arcTo(l, t, l + 2 * r, t + 2 * r, 180, 90, false); track.close(); PathMeasure q = new PathMeasure(track, false); float L = q.getLength() / 60; for (int j = 0; j < 60; j++) { bits[j] = new Path(); q.getSegment(j * L + L * .16f, (j + 1) * L - L * .16f, bits[j], true); } }
        int n = sec ? ss + 1 : mm; float sw = Math.max(10, h * .022f); for (int j = 0; j < 60; j++) { boolean on = j < n; if (on && j == n - 1 && sec) G.outline(bits[j], sw * 2.4f, G.al(ink, .3f)); G.outline(bits[j], sw, on ? G.mix(ink, 0xFF000000, .45f * (1 - (j + 1f) / Math.max(1, n))) : night ? 0xFF0E1013 : 0xFF1A1F26); }
    }
    private void dialFace(float x, float y, float w, float h, float fs) {
        float R = Math.min(w, h) / 2 * .985f, cx = x + w / 2, cy = y + h / 2; boolean side = w > h * 1.75f && !small; if (!night) { Path o = new Path(); o.addCircle(cx, cy, R, Path.Direction.CW); G.shade(o, new SweepGradient(cx, cy, new int[]{0xFF2A3038, 0xFF8C97A6, 0xFF323943, 0xFF79848F, 0xFF262B33, 0xFF9AA5B4, 0xFF343B45, 0xFF6C7682, 0xFF2A3038}, null)); G.dot(cx, cy, R * .945f, 0xFF030405); Path in = new Path(); in.addCircle(cx, cy, R * .93f, Path.Direction.CW); G.shade(in, new RadialGradient(cx, cy - R * .3f, R * 1.2f, 0xFF1D232B, 0xFF07090C, Shader.TileMode.CLAMP)); }
        for (int i = 0; i < 60; i++) { double a = Math.toRadians(i * 6 - 90); boolean m = i % 5 == 0; float c = (float) Math.cos(a), s = (float) Math.sin(a), e = R * .89f, b = e - R * (m ? .1f : .04f); if (night && !m) continue; G.line(cx + c * b, cy + s * b, cx + c * e, cy + s * e, R * (m ? .018f : .008f), m ? soft : 0xFF5F6A78); if (m && !night) { float q = R * .69f; G.text(String.valueOf(i == 0 ? 12 : i / 5), cx + c * q, cy + s * q, R * .15f, i % 15 == 0 ? soft : dim, 0, G.cond); } }
        if (date && !side && !small) G.text(new SimpleDateFormat("EEE d MMM", Locale.US).format(new Date(ms)).toUpperCase(Locale.ROOT), cx, cy + R * .36f, R * .085f, dim, 0, G.bold); if (side) { float g = R + fs * 1.4f; if (date) { G.text(new SimpleDateFormat("EEEE", Locale.US).format(new Date(ms)).toUpperCase(Locale.ROOT), cx - g, cy - fs * 2.6f, fs, dim, 1, G.bold); G.text(new SimpleDateFormat("d", Locale.US).format(new Date(ms)), cx - g, cy, fs * 3.4f, soft, 1, G.black); G.text(new SimpleDateFormat("MMMM", Locale.US).format(new Date(ms)).toUpperCase(Locale.ROOT), cx - g, cy + fs * 2.6f, fs, dim, 1, G.bold); }
            if (info) { float l = cx + g, mw = w / 2 - g, gt = p.d.now("gt"), ct = p.d.now("ct"); if (!p.link.up()) G.para("PC not connected", l, cy, fs, dim, -1, G.reg, mw); else { G.text("GPU", l, cy - fs * 2.4f, fs, dim, -1, G.bold); G.text(Data.n0(gt) + "\u00B0", l + fs * 3, cy - fs * 2.4f, fs * 1.7f, soft, -1, G.cond); G.text("CPU", l, cy - fs * .4f, fs, dim, -1, G.bold); G.text(Data.n0(ct) + "\u00B0", l + fs * 3, cy - fs * .4f, fs * 1.7f, soft, -1, G.cond); if (p.d.playing()) { G.icon("music_note", l + fs * .5f, cy + fs * 1.9f, fs * 1.2f, ink); G.text(G.fit(p.d.med.optString("ti"), fs, G.bold, mw - fs * 1.6f), l + fs * 1.5f, cy + fs * 1.9f, fs, soft, -1, G.bold); G.text(G.fit(p.d.med.optString("ar"), fs * .9f, G.reg, mw - fs * 1.6f), l + fs * 1.5f, cy + fs * 3.3f, fs * .9f, dim, -1, G.reg); } } } }
        float mi = mm + (sec ? ss / 60f : 0); hand(cx, cy, (hh % 12 + mi / 60) * 30, R * .5f, R * .05f, soft); hand(cx, cy, mi * 6, R * .8f, R * .034f, soft); if (sec) { double a = Math.toRadians(ss * 6 - 90); G.line(cx - (float) Math.cos(a) * R * .16f, cy - (float) Math.sin(a) * R * .16f, cx + (float) Math.cos(a) * R * .84f, cy + (float) Math.sin(a) * R * .84f, R * .014f, ink); } G.dot(cx, cy, R * .052f, 0xFF050607); G.dot(cx, cy, R * .038f, ink);
    }
    private void hand(float x, float y, float deg, float len, float w, int col) { G.c.save(); G.c.rotate(deg, x, y); Path q = new Path(); q.moveTo(x - w / 2, y + len * .16f); q.lineTo(x - w / 2, y - len * .9f); q.lineTo(x, y - len); q.lineTo(x + w / 2, y - len * .9f); q.lineTo(x + w / 2, y + len * .16f); q.close(); if (!night) { G.c.save(); G.c.translate(w * .2f, w * .25f); G.path(q, 0x80000000); G.c.restore(); } G.path(q, col); G.c.restore(); }

    private static final String[] NUM = {"twelve", "one", "two", "three", "four", "five", "six", "seven", "eight", "nine", "ten", "eleven", "twelve", "thirteen", "fourteen", "fifteen", "sixteen", "seventeen", "eighteen", "nineteen"}, TEN = {"", "", "twenty", "thirty", "forty", "fifty"};
    private String[] words() { String m = mm == 0 ? "o'clock" : mm < 10 ? "oh " + NUM[mm] : mm < 20 ? NUM[mm] : TEN[mm / 10] + (mm % 10 == 0 ? "" : "-" + NUM[mm % 10]); return new String[]{NUM[hh % 12].toUpperCase(Locale.ROOT), m.toUpperCase(Locale.ROOT), hh < 5 ? "at night" : hh < 12 ? "in the morning" : hh < 17 ? "in the afternoon" : hh < 21 ? "in the evening" : "at night"}; }

    /** Clock on the left, PC and music on the right. The music buttons work. */
    private void cockpit(float x, float y, float w, float h) {
        float lw = w * .53f, rx = x + lw + 36, rw = w - lw - 36; boolean i = info; info = false; float ch = Math.min(h, lw * .56f); face(LCD, x, y + (h - ch) / 2, lw, ch); info = i; float mh = Math.min(300, h * .36f); p.pg.mini(rx, y, rw, mh); p.pg.now(rx, y + mh + 20, rw, h - mh - 20, "ck");
    }
}
