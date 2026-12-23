package app.deckhand;
/** A plate that opens over the panel. */
abstract class Sheet {
    Panel p; long born; boolean lock; String title = ""; float w = 1500, h = 900, x, y;
    abstract void body(float x, float y, float w, float h); void closed() {}
    void frame() { float k = 1 - (float) Math.exp(-(p.now - born) / 55f); if (k < .99f) p.kick(60); float W = Math.min(w, p.x1 - p.x0 + 60), H = Math.min(h, G.H - 60); x = G.W / 2 - W / 2; y = G.H / 2 - H / 2 + (1 - k) * 60; p.zone(x, y, W, H, "sheet", null); G.plate(x, y, W, H, 38, 0xFF343B46, 0xFF171B21); G.fill(x + 60, y + 3, W - 120, 5, 2, G.accent); G.text(title, x + 44, y + 58, 46, G.TXT, -1, G.bold); if (!lock) p.btn(x + W - 108, y + 22, 78, 72, "close", null, "shx", p::closeSheet); body(x + 44, y + 116, W - 88, H - 156); }
}
