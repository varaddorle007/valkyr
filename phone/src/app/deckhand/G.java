package app.deckhand;
import android.content.Context; import android.graphics.*; import android.graphics.drawable.Drawable; import java.util.*;

/** Drawing tools. All sizes are in panel units: a phone is 1080 units high, a tablet a little more, so that there is always enough width. */
final class G {
    static Canvas c; static float W = 2400, H = 1080; static Context ctx; static int accent = 0xFFFF5A36;
    static final int GPU = 0xFF12A594, CPU = 0xFFE27A22, THIRD = 0xFF8E7CF5, GPUL = 0xFF35E0CE, CPUL = 0xFFFFA64D, THIRDL = 0xFFB4A7FF, TXT = 0xFFEDF1F7, DIM = 0xFF9BA6B5, FAINT = 0xFF66717F, RED = 0xFFFF4530, GREEN = 0xFF3BE07A;
    static Typeface reg, bold, wide, cond, black, thin; private static final Paint p = new Paint(3), tx = new Paint(Paint.ANTI_ALIAS_FLAG | Paint.SUBPIXEL_TEXT_FLAG), bm = new Paint(3); private static final RectF r = new RectF(); private static final Path q = new Path(); private static final Map<String, Drawable> icons = new HashMap<>();
    static void init(Context x) { ctx = x; reg = f("'wdth' 100,'wght' 500"); bold = f("'wdth' 104,'wght' 700"); wide = f("'wdth' 145,'wght' 800"); cond = f("'wdth' 78,'wght' 600"); black = f("'wdth' 120,'wght' 900"); thin = f("'wdth' 104,'wght' 180"); }
    private static Typeface f(String v) { return new Typeface.Builder(ctx.getAssets(), "flex.ttf").setFontVariationSettings(v).build(); }

    static int mix(int a, int b, float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; int o = 0; for (int s = 0; s < 32; s += 8) { int x = a >>> s & 255, y = b >>> s & 255; o |= (int) (x + (y - x) * t + .5f) << s; } return o; }
    static int al(int col, float a) { return col & 0xFFFFFF | (int) ((col >>> 24) * Math.max(0, Math.min(1, a))) << 24; }
    /** Lightens dark colours, so that they can be read on the dark panel. */
    static int lift(int c) { float l = lum(c); return l >= .46f ? c : mix(c, 0xFFFFFFFF, (.46f - l) / (1 - l)); }
    static float lum(int c) { return (Color.red(c) * .299f + Color.green(c) * .587f + Color.blue(c) * .114f) / 255; }
    private static void reset(int col) { p.reset(); p.setFlags(3); p.setColor(col); }
    static void fill(float x, float y, float w, float h, float rad, int col) { reset(col); r.set(x, y, x + w, y + h); c.drawRoundRect(r, rad, rad, p); }
    static void grad(float x, float y, float w, float h, float rad, int a, int b) { reset(-1); p.setShader(new LinearGradient(0, y, 0, y + h, a, b, Shader.TileMode.CLAMP)); r.set(x, y, x + w, y + h); c.drawRoundRect(r, rad, rad, p); }
    static void gradH(float x, float y, float w, float h, float rad, int a, int b) { reset(-1); p.setShader(new LinearGradient(x, 0, x + w, 0, a, b, Shader.TileMode.CLAMP)); r.set(x, y, x + w, y + h); c.drawRoundRect(r, rad, rad, p); }
    static void edge(float x, float y, float w, float h, float rad, float sw, int col) { reset(col); p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(sw); r.set(x + sw / 2, y + sw / 2, x + w - sw / 2, y + h - sw / 2); c.drawRoundRect(r, rad, rad, p); }
    static void line(float a, float b, float x, float y, float sw, int col) { reset(col); p.setStrokeWidth(sw); p.setStrokeCap(Paint.Cap.ROUND); c.drawLine(a, b, x, y, p); }
    static void dot(float x, float y, float rad, int col) { reset(col); c.drawCircle(x, y, rad, p); }
    static void ring(float x, float y, float rad, float sw, int col) { reset(col); p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(sw); c.drawCircle(x, y, rad, p); }
    static void arc(float x, float y, float rad, float from, float sweep, float sw, int col, boolean round) { reset(col); p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(sw); p.setStrokeCap(round ? Paint.Cap.ROUND : Paint.Cap.BUTT); r.set(x - rad, y - rad, x + rad, y + rad); c.drawArc(r, from, sweep, false, p); }
    static void glow(float x, float y, float rad, int col) { reset(-1); p.setShader(new RadialGradient(x, y, Math.max(1, rad), new int[]{col, al(col, .35f), al(col, 0)}, new float[]{0, .45f, 1}, Shader.TileMode.CLAMP)); c.drawCircle(x, y, rad, p); }
    static void path(Path t, int col) { reset(col); c.drawPath(t, p); } static void path(Path t, int a, int b, float y0, float y1) { reset(-1); p.setShader(new LinearGradient(0, y0, 0, y1, a, b, Shader.TileMode.CLAMP)); c.drawPath(t, p); }
    static void outline(Path t, float sw, int col) { reset(col); p.setStyle(Paint.Style.STROKE); p.setStrokeWidth(sw); p.setStrokeJoin(Paint.Join.ROUND); p.setStrokeCap(Paint.Cap.ROUND); c.drawPath(t, p); }
    static void shade(Path t, Shader s, float a) { bm.reset(); bm.setFlags(3); bm.setAlpha((int) (a * 255)); bm.setShader(s); c.drawPath(t, bm); }
    static void shade(Path t, Shader s) { reset(-1); p.setShader(s); c.drawPath(t, p); }
    static Path cut(float x, float y, float w, float h, float k) { Path t = new Path(); t.moveTo(x + k, y); t.lineTo(x + w - k, y); t.lineTo(x + w, y + k); t.lineTo(x + w, y + h - k); t.lineTo(x + w - k, y + h); t.lineTo(x + k, y + h); t.lineTo(x, y + h - k); t.lineTo(x, y + k); t.close(); return t; }

    /** A raised metal plate. */
    static void plate(float x, float y, float w, float h, float k, int top, int bot) { path(cut(x - 3, y - 3, w + 6, h + 8, k + 1), 0xE0040507); path(cut(x, y, w, h, k), top, bot, y, y + h); line(x + k + 2, y + 1.5f, x + w - k - 2, y + 1.5f, 2.5f, 0x40FFFFFF); line(x + k, y + h - 1.5f, x + w - k, y + h - 1.5f, 2.5f, 0x70000000); }
    static void plate(float x, float y, float w, float h, float k) { plate(x, y, w, h, k, 0xFF39404B, 0xFF20252D); }
    /** A hole in the metal with dark glass in it. */
    static void well(float x, float y, float w, float h, float rad) { grad(x - 4, y - 4, w + 8, h + 8, rad + 4, 0xFF020304, 0xFF4A535F); grad(x, y, w, h, rad, 0xFF06080B, 0xFF0D1116); grad(x, y, w, Math.min(28, h), rad, 0x90000000, 0x00000000); }

    static void text(String t, float x, float y, float size, int col, int align, Typeface f) { tx.setTypeface(f); tx.setTextSize(size); tx.setColor(col); tx.setTextAlign(align < 0 ? Paint.Align.LEFT : align > 0 ? Paint.Align.RIGHT : Paint.Align.CENTER); c.drawText(t, x, y + size * .355f, tx); }
    static float tw(String t, float size, Typeface f) { tx.setTypeface(f); tx.setTextSize(size); return tx.measureText(t); }
    static String fit(String t, float size, Typeface f, float w) { if (tw(t, size, f) <= w) return t; int n = tx.breakText(t, true, Math.max(1, w - tx.measureText("\u2026")), null); return t.substring(0, Math.max(0, n)).trim() + "\u2026"; }
    static List<String> wrap(String t, float size, Typeface f, float w) { List<String> o = new ArrayList<>(); for (String para : t.split("\n")) { String l = ""; for (String s : para.split(" ")) { String n = l.isEmpty() ? s : l + " " + s; if (!l.isEmpty() && tw(n, size, f) > w) { o.add(l); l = s; } else l = n; } o.add(l); } return o; }
    static float para(String t, float x, float y, float size, int col, int align, Typeface f, float w) { for (String l : wrap(t, size, f, w)) { text(l, x, y, size, col, align, f); y += size * 1.42f; } return y; }

    static final String NAME = "VALKYR";
    /** The logo: three pairs of ground blades, the innermost one glows in the colour of the panel. The numbers are the same as in logo/make_logo.py. */
    private static final float[][] BO = {{7, 13, 50, 86, 50, 77.5f, 18.2f, 21}, {24.5f, 13, 50, 58, 50, 51.5f, 31.2f, 18.6f}, {38, 13, 50, 34, 50, 29, 41.6f, 14.8f}}, BI = {{7, 13, 27.5f, 23.5f, 50, 63.5f, 50, 77.5f, 18.2f, 21}, {24.5f, 13, 36, 19, 50, 43.5f, 50, 51.5f, 31.2f, 18.6f}, {38, 13, 46.2f, 17.2f, 50, 23.8f, 50, 29, 41.6f, 14.8f}};
    static void logo(float cx, float cy, float sz) {
        float k = sz / 86, x0 = cx - 50 * k, y0 = cy - 49.5f * k; glow(cx, y0 + 24 * k, 34 * k, al(accent, .6f)); for (int n = 0; n < 3; n++) { boolean hot = n == 2; Path a = new Path(), b = new Path(); for (int m = 0; m < 2; m++) { facet(a, BI[n], m == 1, x0, y0, k); facet(b, BO[n], m == 1, x0, y0, k); } float t = y0 + 13 * k, e = y0 + BO[n][3] * k; path(a, hot ? mix(accent, 0xFFFFFFFF, .36f) : 0xFFFCFDFF, hot ? accent : 0xFFA8B4C4, t, e); path(b, hot ? mix(accent, 0xFF000000, .08f) : 0xFFB0BBCA, hot ? mix(accent, 0xFF000000, .4f) : 0xFF545F6F, t, e); }
    }
    private static void facet(Path p, float[] q, boolean right, float x, float y, float k) { for (int i = 0; i < q.length; i += 2) { float u = x + (right ? 100 - q[i] : q[i]) * k, v = y + q[i + 1] * k; if (i == 0) p.moveTo(u, v); else p.lineTo(u, v); } p.close(); }
    static void icon(String n, float x, float y, float sz, int col) { Drawable d = icons.get(n); if (d == null) { int id = ctx.getResources().getIdentifier("i_" + n, "drawable", ctx.getPackageName()); if (id == 0) return; d = ctx.getDrawable(id).mutate(); icons.put(n, d); } d.setTint(col); d.setBounds((int) (x - sz / 2), (int) (y - sz / 2), (int) (x + sz / 2), (int) (y + sz / 2)); d.draw(c); }
    static void image(Bitmap b, float x, float y, float w, float h, float rad, float a) { if (b == null) return; bm.reset(); bm.setFlags(3); bm.setAlpha((int) (a * 255)); r.set(x, y, x + w, y + h); if (rad <= 0) { c.drawBitmap(b, null, r, bm); return; } BitmapShader s = new BitmapShader(b, Shader.TileMode.CLAMP, Shader.TileMode.CLAMP); float k = Math.max(w / b.getWidth(), h / b.getHeight()); Matrix m = new Matrix(); m.setScale(k, k); m.postTranslate(x + (w - b.getWidth() * k) / 2, y + (h - b.getHeight() * k) / 2); s.setLocalMatrix(m); bm.setShader(s); c.drawRoundRect(r, rad, rad, bm); }

    // ---- seven-segment digits ----
    private static final int[] SEG = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};
    static float segW(String t, float h) { float w = 0; for (char ch : t.toCharArray()) w += ch == '.' || ch == ':' ? h * .22f : h * .64f; return w - h * .1f; }
    static void seg(String t, float x, float y, float h, int col, int align) {
        float w = segW(t, h); x = align < 0 ? x : align > 0 ? x - w : x - w / 2; c.save(); c.translate(x, y - h / 2); c.skew(-.09f, 0); c.translate(h * .045f, 0); float cx = 0, k = h * .125f, dw = h * .54f, g = h * .018f;
        for (char ch : t.toCharArray()) { if (ch == '.' || ch == ':') { if (ch == '.') dot(cx + h * .06f, h - k * .55f, k * .62f, col); else { dot(cx + h * .07f, h * .3f, k * .6f, col); dot(cx + h * .07f, h * .7f, k * .6f, col); } cx += h * .22f; continue; }
            int m = ch >= '0' && ch <= '9' ? SEG[ch - '0'] : ch == '-' ? 0x40 : 0, off = al(col, .075f); q.reset(); segs(cx, k, dw, h, g, ~m); path(q, off); if (m != 0) { q.reset(); segs(cx, k, dw, h, g, m); path(q, col); } cx += h * .64f; } c.restore();
    }
    private static void segs(float x, float k, float w, float h, float g, int m) { float a = k / 2, mid = h / 2; if ((m & 1) != 0) hz(x + a, a, w - k, k, g); if ((m & 2) != 0) vt(x + w - a, a, mid - a, k, g); if ((m & 4) != 0) vt(x + w - a, mid, mid - a, k, g); if ((m & 8) != 0) hz(x + a, h - a, w - k, k, g); if ((m & 16) != 0) vt(x + a, mid, mid - a, k, g); if ((m & 32) != 0) vt(x + a, a, mid - a, k, g); if ((m & 64) != 0) hz(x + a, mid, w - k, k, g); }
    private static void hz(float x, float y, float w, float k, float g) { float a = k / 2; x += g; w -= 2 * g; q.moveTo(x, y); q.lineTo(x + a, y - a); q.lineTo(x + w - a, y - a); q.lineTo(x + w, y); q.lineTo(x + w - a, y + a); q.lineTo(x + a, y + a); q.close(); }
    private static void vt(float x, float y, float h, float k, float g) { float a = k / 2; y += g; h -= 2 * g; q.moveTo(x, y); q.lineTo(x + a, y + a); q.lineTo(x + a, y + h - a); q.lineTo(x, y + h); q.lineTo(x - a, y + h - a); q.lineTo(x - a, y + a); q.close(); }
}
