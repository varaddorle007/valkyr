# Deckhand

**Your old phone or tablet becomes a control deck for your PC.** Keys for your apps, live PC stats, music and volume, all your lights in one colour, a touchpad, a big clock, and your whole PC screen on the phone. Over your own Wi-Fi, free, no account, no adverts.

![The keys](pictures/deck.png)

---

## Set it up in 5 steps

You need a Windows PC and an Android phone or tablet. It takes about 3 minutes, and you do it only once.

### 1. Put both on the same Wi-Fi

The PC and the phone must use the **same Wi-Fi**.

### 2. Start Deckhand on the PC

**[Click here to download Deckhand.exe](https://github.com/varaddorle007/deckhand/releases/latest/download/Deckhand.exe)**, then double-click it.

> If a blue window says **"Windows protected your PC"**: click **More info**, then **Run anyway**. Windows says this about every new program from a small maker, because the program has no paid certificate. The whole code is on this page if you want to check it.

This window opens:

![The PC window with the square to scan](pictures/pc-pairing.png)

### 3. Get the app on the phone

Point the phone's **camera** at the square on the PC screen and tap the link. The app downloads. Tap it, then tap **Install**.

> The phone may ask to allow apps from this source: allow it. If Play Protect asks, choose to install anyway. It asks because the app does not come from the Play Store.
>
> No camera? Open this on the phone: **[Deckhand.apk](https://github.com/varaddorle007/deckhand/releases/latest/download/Deckhand.apk)**

### 4. Open Deckhand on the phone

Wait a moment. The phone and the PC find each other, and **both show the same number**.

### 5. Say yes on both

- On the PC: **Yes, the same number**
- On the phone: **Same number**

**Done!** From now on the phone connects by itself. In the PC window, switch on **Start with Windows** and you never have to think about it again.

---

## What it can do

### DECK: your own keys

![Making a key](pictures/key-menu.png)

- **Tap** a key to use it.
- **Change a key:** tap the pencil at the top right, then the key. You can choose another app, name, picture and colour.
- **Add a key:** tap the pencil, then an empty place with a **+**.
- **Move a key:** tap the pencil, then hold the key and drag it.
- **More pages:** tap the pencil, then **Page**. A page can also open by itself when a game or program starts: tap the pencil, then the page's name.

A key can open an app, a website, a file or a folder, press a shortcut, type a text, control music and sound, take a screenshot, lock the PC, change the lights, switch one lamp, show a live number such as the FPS, count down a timer, or do several things one after another.

### STATS: how the PC is doing

![Stats](pictures/stats.png)

Temperature, load, clock speed, power, memory, FPS, 1% low, network and disk. Tap a graph to make it big.

### MIXER: music and sound

![Mixer](pictures/mixer.png)

Volume for every program, microphone, and switching between speakers and headphones.

### LIGHTS: everything in one colour

![Lights](pictures/lights.png)

Pick a colour once and mouse, keyboard, lamps and strips all follow. Tap **Add more devices** to add yours. See [which lights work](#which-lights-work).

### PAD: touchpad and keyboard

![Touchpad](pictures/pad.png)

Move the mouse and type on the PC from the sofa.

### CLOCK: a big clock

![Clock](pictures/clock.png)

Ten different clocks in the colour you like. Tap **FULL SCREEN** for the biggest one. With **ALWAYS-ON CLOCK AFTER** the phone turns into a clock by itself when nobody touches it. Tap it and your keys are back.

### Your PC screen on the phone

Tap the **small screen icon to the left of the gear**, then **Yes, show it**. You see the whole PC screen and can use it:

| Button | What it does |
|---|---|
| **Finger** | Touch the picture as if the PC had a touch screen. Hold = right click. Tap the button again for **Mouse** (the picture is a touchpad) or **Watch** (touches do nothing). |
| **Zoom** | Make the picture bigger with two fingers |
| **Type** | Keyboard |
| **Options** | Other screen, smoother picture |
| **Close** | Stop |

The PC tells you when the phone shows its screen, and you can switch this off in Deckhand's window on the PC.

**Do you want a real second screen, with other things on it than on your monitor?** Windows only makes an extra screen when a monitor or a *virtual display driver* is there. Deckhand does not install such a driver. If you add one yourself, choose that screen under **Options**, and the phone shows it.

### Phones and tablets

![On a tablet](pictures/tablet.png)

Works on Android 8 or newer, on small phones, big phones, foldables and tablets.

---

## Which lights work

Lamps are found by themselves: **LIGHTS > Add more devices**. They must be set up in their own app first and be on the same Wi-Fi as the phone.

![Adding a device](pictures/devices.png)

| Light | What you do first |
|---|---|
| WiZ, Philips WiZ | WiZ app: Settings > Security > allow local communication |
| Yeelight | Yeelight app: open the lamp, switch on **LAN control** |
| Govee | Govee app: open the light, settings, switch on **LAN control** (not every Govee light has it) |
| LIFX, WLED, Twinkly, Elgato Key Light | Nothing |
| Philips Hue | Press the round button on the Hue bridge once |
| Nanoleaf | Hold its power button 5 to 7 seconds until it blinks |
| Shelly, Tasmota (lamps and plugs) | Nothing, as long as they have no password |
| Home Assistant | Make a long-lived access token there. Then every light it knows works |
| Smart Life, Tuya, Wipro, Syska, Halonix, Havells and others | Needs a secret key, [see below](#smart-life-and-tuya-lamps) |
| Anything else that has a web address | Choose **Something else: own web address** |
| Razer mouse | Nothing, it works by itself |
| HP Victus or OMEN laptop keyboard | In the PC window switch on **Colour the laptop keyboard**. Windows asks once |
| Other keyboards, mice, fans, memory | Install the free program [OpenRGB](https://openrgb.org), start its **SDK Server**. Deckhand finds it by itself |
| USB keyboard 258A:002A | Tap it on the LIGHTS page and agree. It knows 8 colours |

**What was really tried:** the Razer mouse was tested with a real one. The lamps, plugs, Home Assistant and OpenRGB were tested with small stand-in programs that speak the same language as the real devices, not with the real devices. The two keyboards are not confirmed yet. If yours does not work, please open an [issue](https://github.com/varaddorle007/deckhand/issues) and say which one it is.

### Smart Life and Tuya lamps

These lamps only listen to somebody who knows their secret "local key", and their app does not show it. This part is for a grown-up who does not mind a black window with text:

1. Make a free account at [platform.tuya.com](https://platform.tuya.com), create a cloud project there, and link your Smart Life app to it (the site shows a square, and you scan it in the app).
2. Install [Python](https://www.python.org) on the PC. Then run `python -m pip install tinytuya` and after that `python -m tinytuya wizard`.
3. The wizard asks for the project's ID and secret and then lists your lamps. Copy the 16 characters called **Local Key**.
4. On the phone: **LIGHTS > Add more devices > Smart Life / Tuya** and paste the key.

If you set the lamp up again in its app, it gets a new key.

---

## Does it slow the PC down?

No. The phone does the drawing, the graphs and the lamps. The PC part only measures what the phone is showing at that moment, and it shuts its working part completely when the phone leaves.

![Connected](pictures/pc-window.png)

Measured on a laptop with a Ryzen 7 7840HS (all 16 threads = 100 %):

| | Processor | Memory (RAM) |
|---|---|---|
| Phone not connected | 0.00 % | about 1 MB |
| Phone connected (clock, stats, mixer) | 0.02 % | 7 to 22 MB |
| Phone shows the whole PC screen, video playing | 0.4 % | about 70 MB, and 5 to 6 % of the graphics card |

The window of the PC program needs some memory of its own while it is open. Close it, Deckhand keeps running.

## Is it safe?

- Phone and PC talk **directly** to each other in your own Wi-Fi, encrypted. Nothing goes to the internet and nothing is collected.
- A new phone gets in only after somebody at the PC says **Yes, the same number**.
- Deckhand opens no door in the Windows firewall and needs no administrator rights. Only the laptop keyboard colours ask for them, once.
- Whoever holds your paired phone can use your PC. If you lose it: PC window > **Forget all phones**.

---

## If something does not work

| What you see | What to do |
|---|---|
| The phone stays on **Ready to pair** | Is Deckhand open on the PC? Click **Pair a phone** there. Are both on the same Wi-Fi? Guest Wi-Fi often stops devices from seeing each other. |
| The phone does not find the PC any more | Close the app and open it again. If you use a VPN on the phone, switch it off. |
| I cannot find the PC window | Click the Deckhand icon near the clock. It may be behind the small arrow **^**. Or double-click Deckhand.exe again. |
| No FPS | The number only appears while a game or program in front is drawing new pictures. |
| No processor temperature | Windows gives this number to normal programs only on PCs with an AMD processor and AMD's graphics driver. On Intel it stays empty. |
| Touches do nothing in one program | It runs as administrator. Windows does not let normal programs press keys there. |
| A film is black on the phone | Netflix and others protect their picture. Deckhand cannot show it. |
| The PC screen on the phone is slow or jumps | Go closer to the router or use its 5 GHz Wi-Fi. In **Options** switch **Extra smooth** off. |
| A lamp is not found | Look in the [list](#which-lights-work) for what it needs first. It must be on the same Wi-Fi as the phone. |

**Remove Deckhand:** in the PC window switch off **Start with Windows** and **Colour the laptop keyboard**. Right-click the icon near the clock, choose **Exit**, and delete Deckhand.exe. Its settings are in `%LOCALAPPDATA%\Deckhand`. On the phone, uninstall the app like any other.

**Needs:** 64-bit Windows 10 or 11 (tested on 11), and Android 8 or newer (tested on a Vivo V20 with Android 13 and on virtual phones and tablets with Android 16).

---

## For people who write code

| Folder | What is in it |
|---|---|
| `pc/` | The Windows program, C++ with nothing but Windows itself. `pc\build.bat` builds it with Microsoft's Build Tools; set your paths in `pc\env.bat`. |
| `phone/` | The Android app, plain Java, no Gradle and no libraries. `bash phone/build.sh` builds it with the Android SDK. The first build makes its own signing key. |
| `tests/` | Stand-in phone, lamps and OpenRGB for trying things without the real devices. `pc\build.bat test` makes a test build that only talks to this PC. |

How it works: the phone listens (TCP 47815, UDP 47816) and the PC connects to it, so the Windows firewall never has to open. Pairing compares a six-digit number on both screens, and after that everything is encrypted. The PC screen goes to the phone as H.264 made by the graphics card, and only when something on it changes.

### Thanks

Light languages were learned from [OpenRazer](https://github.com/openrazer/openrazer), [TinyTuya](https://github.com/jasonacox/tinytuya), [OpenRGB](https://gitlab.com/CalcProgrammer1/OpenRGB), [OmenMon](https://github.com/OmenMon/OmenMon), an [HP keyboard patch for Linux](https://lkml.indiana.edu/2605.2/02372.html) and [redragon-control-center](https://github.com/ehyenmanft/redragon-control-center). Letters: Roboto Flex (SIL Open Font License). Symbols: Google Material Icons (Apache License 2.0). Both licences are in [`licenses/`](licenses).

Deckhand is not made or approved by Elgato, Razer, HP, Philips or any other maker named here.
