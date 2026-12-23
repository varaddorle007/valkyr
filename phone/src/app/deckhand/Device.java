package app.deckhand;
import org.json.*; import java.io.*; import java.net.*; import java.nio.*; import java.nio.charset.StandardCharsets; import java.util.*; import java.util.concurrent.*;

/** Lamps, light strips and plugs on the Wi-Fi, spoken to straight from the phone. The PC has nothing to do with it. */
final class Device {
    /** kind, name, how to get it ready */
    static final String[][] KINDS = {
        {"wiz", "WiZ / Philips WiZ", "Set the lamp up in the WiZ app first. In that app: Settings, Security, allow local communication."},
        {"hue", "Philips Hue", "Needs the Hue bridge (the small white box). You press its round button once."},
        {"tuya", "Smart Life / Tuya", "Also sold as Wipro, Syska, Halonix, Havells, Orient, Gosund and many more. These lamps only listen to somebody who knows their secret key, and the Smart Life app does not show it. The guide on GitHub tells how to get it."},
        {"yee", "Yeelight", "In the Yeelight app open the lamp and switch on \"LAN control\"."},
        {"govee", "Govee", "In the Govee app open the light, then its settings, and switch on \"LAN control\". Not every Govee light has that."},
        {"lifx", "LIFX", "Nothing to prepare. The lamp must be on the same Wi-Fi."},
        {"wled", "WLED light strip", "Nothing to prepare. The strip must be on the same Wi-Fi."},
        {"nano", "Nanoleaf", "You hold the power button for 5 to 7 seconds until the lights blink."},
        {"twinkly", "Twinkly", "Set it up in the Twinkly app first. Nothing else to prepare."},
        {"elg", "Elgato Key Light and Light Strip", "Nothing to prepare. A Key Light has no colours, it turns warmer or cooler."},
        {"shelly", "Shelly lamps and plugs", "Works while no password is set on the Shelly. Plugs switch on and off with the lights."},
        {"tas", "Tasmota lamps and plugs", "Works while no web password is set. Plugs switch on and off with the lights."},
        {"ha", "Home Assistant (everything in it)", "Every light and switch that Home Assistant knows. Make a \"long-lived access token\" there (your profile, Security) and paste it here."},
        {"url", "Something else: own web address", "Anything that can be switched by opening a web address: ESPHome, openHAB, Node-RED, IFTTT webhooks and more. {hex} {r} {g} {b} {brightness} are filled in."}};
    static String[] info(String kind) { for (String[] k : KINDS) if (k[0].equals(kind)) return k; return new String[]{kind, kind, ""}; }

    final String kind, ip; String name, key = "", sub = "", id = "", ver = ""; boolean on = true; volatile boolean ok = true; volatile String why = "";
    private long last; private volatile int[] next; private boolean queued, powered; private int lastC = -1, lastB = -1, n = 1; boolean dark; private Socket ys; private DatagramSocket so; private Tuya tu; private String token = ""; private final Object one = new Object();
    Device(String kind, String ip, String name) { this.kind = kind; this.ip = ip; this.name = name; }
    Device with(String key, String sub) { this.key = key; this.sub = sub; return this; }
    JSONObject json() { return Store.o("k", kind, "ip", ip, "n", name, "on", on, "key", key, "sub", sub, "id", id, "ver", ver); }
    static Device of(JSONObject o) { Device b = new Device(o.optString("k"), o.optString("ip"), o.optString("n")); b.on = o.optBoolean("on", true); b.key = o.optString("key"); b.sub = o.optString("sub"); b.id = o.optString("id"); b.ver = o.optString("ver"); return b; }
    String uid() { return kind + "|" + ip + "|" + (kind.equals("url") ? key : sub); }
    boolean plug() { return kind.equals("shelly") && (sub.equals("relay") || sub.equals("switch")) || kind.equals("ha") && !sub.startsWith("light."); }
    /** Shortest time between two orders. Yeelight allows 60 a minute, a Hue room one a second. */
    int gap() { if (!ok) return 3000; switch (kind) { case "yee": return 1100; case "hue": return sub.startsWith("groups") ? 1100 : 250; case "url": return 1000; case "ha": case "tuya": return 400; case "twinkly": return 500; case "wled": case "nano": case "tas": case "shelly": case "elg": return 250; default: return 120; } }
    /** Not made for a new colour several times a second. */
    boolean slow() { return kind.equals("url") || plug(); }

    private static final ScheduledExecutorService timer = Executors.newSingleThreadScheduledExecutor(); private static final ExecutorService ex = Executors.newCachedThreadPool();
    /** Only the newest colour is kept while the lamp is busy, so dragging the wheel never builds a queue. A lamp that is gone never holds up the others. */
    synchronized void set(int rgb, int bright, boolean off, int fadeMs) { dark = off; next = new int[]{rgb & 0xFFFFFF, Math.max(1, Math.min(100, bright)), off ? 1 : 0, fadeMs}; if (queued) return; queued = true; long wait = Math.max(0, last + gap() - System.currentTimeMillis()); if (wait == 0) ex.execute(this::work); else timer.schedule(() -> ex.execute(this::work), wait, TimeUnit.MILLISECONDS); }
    private void work() { synchronized (one) { int[] v; synchronized (this) { v = next; queued = false; last = System.currentTimeMillis(); } if (v == null) return; try { apply(v[0], v[1], v[2] == 1, v[3]); ok = true; why = ""; } catch (Exception e) { ok = false; powered = false; why = why(e); android.util.Log.i("Deckhand", kind + ": " + e); } } }

    static String why(Exception e) { return e instanceof SocketTimeoutException || e instanceof ConnectException || e instanceof NoRouteToHostException || e instanceof EOFException || e.getMessage() == null ? "No answer" : e instanceof JSONException ? "It gave an odd answer" : e.getMessage(); }
    private void apply(int c, int br, boolean off, int fade) throws Exception {
        int r = c >> 16 & 255, g = c >> 8 & 255, b = c & 255; float[] v = new float[3]; android.graphics.Color.colorToHSV(0xFF000000 | c, v); int h = Math.round(v[0]) % 360, s = Math.round(v[1] * 100), l = Math.max(1, Math.round(v[2] * br));
        switch (kind) {
            case "wiz": ask(off ? "{\"id\":" + (n++ & 32767) + ",\"method\":\"setPilot\",\"params\":{\"state\":false}}" : "{\"id\":" + (n++ & 32767) + ",\"method\":\"setPilot\",\"params\":{\"state\":true,\"r\":" + r + ",\"g\":" + g + ",\"b\":" + b + (r == 255 && g == 255 && b == 255 ? ",\"w\":255,\"c\":255" : "") + ",\"dimming\":" + Math.max(10, br) + "}}", 38899); break;
            case "yee": { if (off) { yee("set_power", "\"off\",\"smooth\",400"); powered = false; break; } if (!powered) { yee("set_power", "\"on\",\"smooth\",300"); powered = true; lastC = -1; } if (c != lastC || br != lastB) { yee("set_scene", "\"color\"," + Math.max(1, c) + "," + br); lastC = c; lastB = br; } break; }
            case "lifx": { ByteBuffer p = ByteBuffer.allocate(13).order(ByteOrder.LITTLE_ENDIAN); if (off) { udp(lifx(117, ByteBuffer.allocate(6).order(ByteOrder.LITTLE_ENDIAN).putShort((short) 0).putInt(400).array(), false), 56700); powered = false; break; } if (!powered) { udp(lifx(117, ByteBuffer.allocate(6).order(ByteOrder.LITTLE_ENDIAN).putShort((short) 65535).putInt(200).array(), false), 56700); powered = true; } p.put((byte) 0).putShort((short) (int) (v[0] / 360 * 65535)).putShort((short) (int) (v[1] * 65535)).putShort((short) (int) (v[2] * br / 100 * 65535)).putShort((short) 5000).putInt(fade); udp(lifx(102, p.array(), false), 56700); break; }
            case "govee": { if (off) { gov("turn", "{\"value\":0}"); powered = false; break; } if (!powered) { gov("turn", "{\"value\":1}"); powered = true; lastB = -1; } if (br != lastB) { gov("brightness", "{\"value\":" + br + "}"); lastB = br; } gov("colorwc", "{\"color\":{\"r\":" + r + ",\"g\":" + g + ",\"b\":" + b + "},\"colorTemInKelvin\":0}"); break; }
            case "wled": http("POST", "http://" + ip + "/json/state", off ? "{\"on\":false,\"transition\":4}" : "{\"on\":true,\"bri\":" + Math.max(1, br * 255 / 100) + ",\"transition\":" + fade / 100 + ",\"seg\":{\"fx\":0,\"col\":[[" + r + "," + g + "," + b + "]]}}", null); break;
            case "hue": { String a = http("PUT", "http://" + ip + "/api/" + key + "/" + sub, off ? "{\"on\":false}" : "{\"on\":true,\"bri\":" + Math.max(1, l * 254 / 100) + ",\"hue\":" + (int) (v[0] / 360 * 65535) + ",\"sat\":" + s * 254 / 100 + ",\"transitiontime\":" + fade / 100 + "}", null); if (a.contains("unauthorized")) throw new IOException("The bridge forgot this phone. Add it again"); break; }
            case "nano": http("PUT", "http://" + ip + ":16021/api/v1/" + key + "/state", off ? "{\"on\":{\"value\":false}}" : "{\"on\":{\"value\":true},\"hue\":{\"value\":" + h + "},\"sat\":{\"value\":" + s + "},\"brightness\":{\"value\":" + l + "}}", null); break;
            case "elg": http("PUT", "http://" + ip + ":9123/elgato/lights", "{\"numberOfLights\":1,\"lights\":[{\"on\":" + (off ? "0" : "1,\"brightness\":" + Math.max(3, l) + (sub.equals("strip") ? ",\"hue\":" + h + ",\"saturation\":" + s : ",\"temperature\":" + Math.round(143 + 201 * (r - b + 255) / 510f))) + "}]}", null); break;
            case "tas": { String a = http("GET", "http://" + ip + "/cm?cmnd=" + URLEncoder.encode(off ? "Power Off" : (powered ? "" : "Backlog Power On;") + "HSBColor " + h + "," + s + "," + l, "UTF-8"), null, null); if (a.contains("WARNING")) throw new IOException("It has a password set"); powered = !off; break; }
            case "shelly": { String u = "http://" + ip; switch (sub) { case "color": u += off ? "/color/0?turn=off" : "/color/0?turn=on&red=" + r + "&green=" + g + "&blue=" + b + "&white=0&gain=" + br; break; case "rgb": case "rgbw": case "rgbcct": u += "/rpc/" + sub.toUpperCase(Locale.ROOT) + ".Set?id=0&on=" + !off + (off ? "" : "&brightness=" + br + "&rgb=" + URLEncoder.encode("[" + r + "," + g + "," + b + "]", "UTF-8")); break; case "cct": case "light": u += "/rpc/" + (sub.equals("cct") ? "CCT" : "Light") + ".Set?id=0&on=" + !off + (off ? "" : "&brightness=" + l); break; case "switch": u += "/rpc/Switch.Set?id=0&on=" + !off; break; default: u += "/relay/0?turn=" + (off ? "off" : "on"); } http("GET", u, null, null); break; }
            case "twinkly": { for (int t = 0; ; t++) try { if (token.isEmpty()) { JSONObject o = new JSONObject(http("POST", "http://" + ip + "/xled/v1/login", "{\"challenge\":\"AAECAwQFBgcICQoLDA0ODxAREhMUFRYXGBkaGxwdHh8=\"}", null)); token = o.getString("authentication_token"); http("POST", "http://" + ip + "/xled/v1/verify", "{\"challenge-response\":\"" + o.optString("challenge-response") + "\"}", token); powered = false; }
                if (off) { http("POST", "http://" + ip + "/xled/v1/led/mode", "{\"mode\":\"off\"}", token); powered = false; } else { http("POST", "http://" + ip + "/xled/v1/led/color", "{\"red\":" + r * br / 100 + ",\"green\":" + g * br / 100 + ",\"blue\":" + b * br / 100 + "}", token); if (!powered) { http("POST", "http://" + ip + "/xled/v1/led/mode", "{\"mode\":\"color\"}", token); powered = true; } } break; } catch (Refused e) { token = ""; if (t > 0) throw e; } break; }
            case "tuya": if (tu == null) tu = new Tuya(ip, id, key, ver); tu.set(r, g, b, v, br, off); break;
            case "ha": { boolean lamp = sub.startsWith("light."); http("POST", "http://" + ip + "/api/services/" + (lamp ? "light" : "homeassistant") + (off ? "/turn_off" : "/turn_on"), off || !lamp ? "{\"entity_id\":\"" + sub + "\"}" : "{\"entity_id\":\"" + sub + "\",\"rgb_color\":[" + r + "," + g + "," + b + "],\"brightness_pct\":" + br + ",\"transition\":" + fade / 1000f + "}", "Bearer " + key); break; }
            case "url": { String u = off ? sub : key; if (u.isEmpty()) break; http("GET", u.replace("{hex}", String.format("%06X", c)).replace("{r}", "" + r).replace("{g}", "" + g).replace("{b}", "" + b).replace("{brightness}", "" + br), null, null); break; }
            default: throw new IOException("Unknown device");
        }
    }

    // ---- web ----
    static final class Refused extends IOException { Refused() { super("It did not let this phone in"); } }
    static String http(String how, String url, String body, String auth) throws IOException { return http(how, url, body, auth, 1800); }
    static String http(String how, String url, String body, String auth, int ms) throws IOException {
        HttpURLConnection c = (HttpURLConnection) new URL(url).openConnection(); c.setConnectTimeout(ms); c.setReadTimeout(ms + 700); c.setRequestMethod(how); c.setInstanceFollowRedirects(false); c.setUseCaches(false); if (auth != null) c.setRequestProperty(auth.startsWith("Bearer") ? "Authorization" : "X-Auth-Token", auth);
        if (body != null) { byte[] b = body.getBytes(StandardCharsets.UTF_8); c.setDoOutput(true); c.setRequestProperty("Content-Type", "application/json"); c.setFixedLengthStreamingMode(b.length); try (OutputStream o = c.getOutputStream()) { o.write(b); } }
        int r = c.getResponseCode(); ByteArrayOutputStream o = new ByteArrayOutputStream(); try (InputStream in = r >= 400 ? c.getErrorStream() : c.getInputStream()) { byte[] b = new byte[8192]; int k; while (in != null && (k = in.read(b)) > 0 && o.size() < 4 << 20) o.write(b, 0, k); } if (r == 401 || r == 403) throw new Refused(); if (r >= 400) throw new IOException("It answered with error " + r); return new String(o.toByteArray(), StandardCharsets.UTF_8);
    }
    // ---- the others ----
    private void udp(byte[] b, int port) throws IOException { if (so == null || so.isClosed()) { so = new DatagramSocket(); so.setSoTimeout(700); } so.send(new DatagramPacket(b, b.length, InetAddress.getByName(ip), port)); }
    private void ask(String m, int port) throws IOException { byte[] b = m.getBytes(StandardCharsets.UTF_8); for (int t = 0; t < 2; t++) { udp(b, port); try { so.receive(new DatagramPacket(new byte[1500], 1500)); return; } catch (SocketTimeoutException ignored) {} } throw new IOException("No answer"); }
    private void gov(String c, String d) throws IOException { udp(("{\"msg\":{\"cmd\":\"" + c + "\",\"data\":" + d + "}}").getBytes(), 4003); }
    private void yee(String m, String p) throws IOException { for (int t = 0; ; t++) try { if (ys == null || ys.isClosed()) { ys = new Socket(); ys.connect(new InetSocketAddress(ip, 55443), 1500); ys.setSoTimeout(1500); } ys.getOutputStream().write(("{\"id\":" + n++ + ",\"method\":\"" + m + "\",\"params\":[" + p + "]}\r\n").getBytes()); byte[] b = new byte[2048]; int k = ys.getInputStream().read(b); if (k <= 0) throw new IOException("closed"); String r = new String(b, 0, k); if (r.contains("\"error\"") && !r.contains("\"result\"")) throw new IllegalStateException(r.contains("quota") ? "Too many colour changes in a minute" : "The lamp refused"); return; } catch (IOException e) { try { if (ys != null) ys.close(); } catch (IOException ignored) {} ys = null; powered = false; if (t > 0) throw new IOException("Not reachable. Is \"LAN control\" on in the Yeelight app?"); } }
    private static byte[] lifx(int type, byte[] pay, boolean all) { ByteBuffer b = ByteBuffer.allocate(36 + pay.length).order(ByteOrder.LITTLE_ENDIAN); b.putShort((short) (36 + pay.length)).putShort((short) (1024 | 0x1000 | (all ? 0x2000 : 0))).putInt(0x44484B31).putLong(0).putInt(0).putShort((short) 0).put((byte) 0).put((byte) 0).putLong(0).putShort((short) type).putShort((short) 0).put(pay); return b.array(); }

    // ================= looking for devices =================
    interface Found { void got(Device b); }
    /** Asks the Wi-Fi which lamps are there. Runs only when somebody presses the button. one = null: everywhere. */
    static void find(String one, Found f, Runnable end) {
        Set<String> had = Collections.synchronizedSet(new HashSet<>()); Found g = d -> { if (had.add(d.kind + d.ip)) f.got(d); }; Thread[] t = {new Thread(() -> shout(one, g)), new Thread(() -> web(one, g)), new Thread(() -> Tuya.listen(one, g, 6667)), new Thread(() -> Tuya.listen(one, g, 6666))};
        for (Thread x : t) { x.setDaemon(true); x.start(); } new Thread(() -> { for (Thread x : t) try { x.join(12000); } catch (InterruptedException ignored) {} end.run(); }).start();
    }
    private static boolean wifi(String n) { return n.startsWith("wlan") || n.startsWith("ap") || n.startsWith("swlan") || n.startsWith("eth") || n.startsWith("softap"); }
    private static List<InterfaceAddress> nets() { List<InterfaceAddress> l = new ArrayList<>(); try { for (NetworkInterface n : Collections.list(NetworkInterface.getNetworkInterfaces())) if (n.isUp() && !n.isLoopback() && wifi(n.getName())) for (InterfaceAddress a : n.getInterfaceAddresses()) if (a.getAddress() instanceof Inet4Address) l.add(a); } catch (SocketException ignored) {} return l; }
    private static void shout(String one, Found f) {
        List<String> to = new ArrayList<>(); if (one != null) to.add(one); else { to.add("255.255.255.255"); for (InterfaceAddress a : nets()) if (a.getBroadcast() != null) to.add(a.getBroadcast().getHostAddress()); }
        try (DatagramSocket s = new DatagramSocket(null)) { s.setReuseAddress(true); s.setBroadcast(true); s.bind(new InetSocketAddress(4002)); s.setSoTimeout(250); byte[] wiz = "{\"method\":\"getPilot\",\"params\":{}}".getBytes(), gov = "{\"msg\":{\"cmd\":\"scan\",\"data\":{\"account_topic\":\"reserve\"}}}".getBytes(), yee = "M-SEARCH * HTTP/1.1\r\nHOST: 239.255.255.250:1982\r\nMAN: \"ssdp:discover\"\r\nST: wifi_bulb\r\n".getBytes(), lx = lifx(2, new byte[0], true); long t0 = System.currentTimeMillis(), nx = 0; int len = one == null ? 5000 : 2500;
            while (System.currentTimeMillis() - t0 < len) { if (System.currentTimeMillis() >= nx) { nx = System.currentTimeMillis() + 1200; for (String a : to) { tx(s, wiz, a, 38899); tx(s, lx, a, 56700); tx(s, gov, one == null ? "239.255.255.250" : a, 4001); if (one == null) tx(s, yee, "239.255.255.250", 1982); } } byte[] b = new byte[2048]; DatagramPacket p = new DatagramPacket(b, b.length); try { s.receive(p); } catch (SocketTimeoutException e) { continue; } String ip = p.getAddress().getHostAddress(), r = new String(b, 0, p.getLength(), StandardCharsets.UTF_8);
                if (r.contains("getPilot") && r.contains("result")) f.got(new Device("wiz", ip, "WiZ lamp")); else if (r.contains("yeelight://")) f.got(new Device("yee", ip, "Yeelight lamp")); else if (r.contains("\"scan\"") && r.contains("sku")) f.got(new Device("govee", ip, "Govee light")); else if (p.getPort() == 56700 && p.getLength() >= 41 && b[32] == 3) f.got(new Device("lifx", ip, "LIFX lamp")); }
        } catch (IOException e) { android.util.Log.i("Deckhand", "search: " + e); }
        if (one != null) try (Socket y = new Socket()) { y.connect(new InetSocketAddress(one, 55443), 1200); f.got(new Device("yee", one, "Yeelight lamp")); } catch (IOException ignored) {}
    }
    private static void tx(DatagramSocket s, byte[] b, String ip, int port) { try { s.send(new DatagramPacket(b, b.length, InetAddress.getByName(ip), port)); } catch (IOException ignored) {} }
    /** Knocks once at every address of the own Wi-Fi and asks those that open what they are. */
    private static void web(String one, Found f) {
        Set<String> to = new LinkedHashSet<>(); if (one != null) to.add(one); else for (InterfaceAddress a : nets()) { String me = a.getAddress().getHostAddress(), p = me.substring(0, me.lastIndexOf('.') + 1); for (int i = 1; i < 255; i++) if (!(p + i).equals(me)) to.add(p + i); }
        ExecutorService q = Executors.newFixedThreadPool(48); for (String ip : to) q.execute(() -> who(ip, f)); q.shutdown(); try { q.awaitTermination(11, TimeUnit.SECONDS); } catch (InterruptedException ignored) {} q.shutdownNow();
    }
    /** 2 open, 1 there but closed, 0 nobody */
    private static int knock(String ip, int port) { try (Socket s = new Socket()) { s.connect(new InetSocketAddress(ip, port), 700); return 2; } catch (ConnectException e) { return String.valueOf(e.getMessage()).contains("REFUSED") ? 1 : 0; } catch (IOException e) { return 0; } }
    private static String get(String u) { try { return http("GET", u, null, null, 1200); } catch (IOException | RuntimeException e) { return ""; } }
    private static JSONObject js(String s) { try { return new JSONObject(s); } catch (JSONException e) { return new JSONObject(); } }
    private static void who(String ip, Found f) {
        int w = knock(ip, 80); if (w == 0) return; String u = "http://" + ip; JSONObject o;
        if (knock(ip, 9123) == 2) { o = js(get(u + ":9123/elgato/accessory-info")); String p = o.optString("productName"); if (!p.isEmpty()) { f.got(new Device("elg", ip, o.optString("displayName").isEmpty() ? p : o.optString("displayName")).with("", p.contains("Strip") ? "strip" : "")); } }
        if (knock(ip, 16021) == 2) f.got(new Device("nano", ip, "Nanoleaf")); if (knock(ip, 8123) == 2 && get(u + ":8123/manifest.json").contains("Home Assistant")) f.got(new Device("ha", ip + ":8123", "Home Assistant")); if (w != 2) return;
        o = js(get(u + "/json/info")); if (o.has("leds") && o.has("ver")) { f.got(new Device("wled", ip, o.optString("name", "WLED"))); return; }
        o = js(get(u + "/shelly")); if (o.has("mac") && (o.has("type") || o.has("gen"))) { String t = o.optString("type"), app = o.optString("app"); boolean two = o.optInt("gen") >= 2; String part = "switch"; if (two) { JSONObject st = js(get(u + "/rpc/Shelly.GetStatus")); for (String c : new String[]{"rgbcct", "rgbw", "rgb", "cct", "light"}) if (st.has(c + ":0")) { part = c; break; } } String nm = o.optString("name"); f.got(new Device("shelly", ip, nm.isEmpty() || nm.equals("null") ? "Shelly " + (two ? app : t) : nm).with("", two ? part : t.startsWith("SHBLB") || t.startsWith("SHCB") || t.startsWith("SHRGBW") ? "color" : "relay")); return; }
        o = js(get(u + "/api/0/config")); if (o.has("bridgeid")) { f.got(new Device("hue", ip, o.optString("name", "Philips Hue"))); return; }
        o = js(get(u + "/xled/v1/gestalt")); if (o.has("product_name")) { f.got(new Device("twinkly", ip, o.optString("device_name", "Twinkly"))); return; }
        o = js(get(u + "/cm?cmnd=Status")); JSONObject t = o.optJSONObject("Status"); if (t != null) { JSONArray n = t.optJSONArray("FriendlyName"); f.got(new Device("tas", ip, t.optString("DeviceName", n == null ? "Tasmota" : n.optString(0, "Tasmota")))); }
    }

    // ---- devices that want to be asked first. These wait for an answer, so never call them from the screen's own thread ----
    /** Hue: works for 30 seconds after the round button was pressed. */
    static String hueKey(String ip) throws Exception { String a = http("POST", "http://" + ip + "/api", "{\"devicetype\":\"deckhand#phone\"}", null); JSONObject o = new JSONArray(a).getJSONObject(0); if (o.has("success")) return o.getJSONObject("success").getString("username"); throw new IOException(o.getJSONObject("error").optInt("type") == 101 ? "Press the round button on the bridge first" : o.getJSONObject("error").optString("description")); }
    static List<Device> hueLamps(String ip, String key) throws Exception { List<Device> l = new ArrayList<>(); l.add(new Device("hue", ip, "All Hue lamps").with(key, "groups/0/action")); for (String w : new String[]{"groups", "lights"}) { JSONObject o = new JSONObject(http("GET", "http://" + ip + "/api/" + key + "/" + w, null, null)); for (Iterator<String> i = o.keys(); i.hasNext(); ) { String k = i.next(); JSONObject x = o.getJSONObject(k); if (w.equals("groups") && !x.optString("type").equals("Room") && !x.optString("type").equals("Zone")) continue; l.add(new Device("hue", ip, x.optString("name")).with(key, w + "/" + k + (w.equals("groups") ? "/action" : "/state"))); } } return l; }
    static String nanoKey(String ip) throws Exception { try { return new JSONObject(http("POST", "http://" + ip + ":16021/api/v1/new", "", null)).getString("auth_token"); } catch (Refused e) { throw new IOException("Hold the power button until the lights blink"); } }
    static List<Device> haThings(String ip, String key) throws Exception { List<Device> l = new ArrayList<>(); JSONArray a = new JSONArray(http("GET", "http://" + ip + "/api/states", null, "Bearer " + key, 6000)); for (int i = 0; i < a.length(); i++) { JSONObject o = a.getJSONObject(i); String e = o.optString("entity_id"); if (e.startsWith("light.") || e.startsWith("switch.")) { JSONObject t = o.optJSONObject("attributes"); l.add(new Device("ha", ip, t == null ? e : t.optString("friendly_name", e)).with(key, e)); } } l.sort((x, y) -> x.sub.startsWith("light.") != y.sub.startsWith("light.") ? x.sub.startsWith("light.") ? -1 : 1 : x.name.compareToIgnoreCase(y.name)); return l; }
}
