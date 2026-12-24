<p align="center"><img src="logo/valkyr.png" width="150" alt="The Valkyr logo"></p>
<h1 align="center">VALKYR</h1>

**Your old phone or tablet becomes a control deck for your PC.** Keys for your apps, shortcuts for 80 programs, a gaming mode that gets the PC ready for a game, live PC stats, music and volume, your AI agents, all your lights in one colour, a big clock, a touchpad, and your PC screen on the phone, or the phone as a second monitor. Over your own Wi-Fi, free, no account, no adverts.

![The keys](pictures/deck.png)

---

## Set it up in 5 steps

You need a Windows PC and an Android phone or tablet. It takes about 3 minutes, and you do it only once.

### 1. Put both on the same Wi-Fi

The PC and the phone must use the **same Wi-Fi**.

### 2. Start Valkyr on the PC

**[Click here to download Valkyr.exe](https://github.com/varaddorle007/valkyr/releases/latest/download/Valkyr.exe)**, then double-click it.

> If a blue window says **"Windows protected your PC"**: click **More info**, then **Run anyway**. Windows says this about every new program from a small maker, because the program has no paid certificate. The whole code is on this page if you want to check it.

This window opens:

![The PC window with the square to scan](pictures/pc-pairing.png)

### 3. Get the app on the phone

Point the phone's **camera** at the square on the PC screen and tap the link. The app downloads. Tap it, then tap **Install**.

> The phone may ask to allow apps from this source: allow it. If Play Protect asks, choose to install anyway. It asks because the app does not come from the Play Store.
>
> No camera? Open this on the phone: **[Valkyr.apk](https://github.com/varaddorle007/valkyr/releases/latest/download/Valkyr.apk)**

### 4. Open Valkyr on the phone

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
- **More pages:** tap the pencil, then **Page**. If you want, a page opens by itself when a game or program starts: tap the pencil, then the page's name.
- **Easier with a mouse?** Do all of it [in Valkyr's window on the PC](#change-everything-on-the-pc).

A key can open an app, a website, a file or a folder, press a shortcut, type a text, control music and sound, take a screenshot, lock the PC, change the lights, switch one lamp, show a live number such as the FPS, count down a timer, or do several things one after another.

### GAMING MODE: tap the logo

![Gaming mode](pictures/gaming.png)

Tap the **VALKYR logo** at the top. The panel turns red and black, the PC gets ready for your game, and the gaming window opens there. Tap the logo again to go back to your keys: gaming mode stays on until you tap the big **ON** button or the game closes.

**What it does on the PC**, and every one of these has its own switch:

| | |
|---|---|
| **Windows power mode** | goes to Best performance |
| **Screen speed** | goes to the fastest your screen can do |
| **NVIDIA FPS limit** | is taken away, or set to what you choose |
| **Windows Game Mode** | is switched on |
| **The game goes first** | the game is served before other programs |
| **Other apps step back** | what runs in the background gets less of the processor. Nothing is closed unless you ask for it |

**Everything is put back** when you switch it off or when the game closes (if you switched it on by hand, it waits 2 minutes first, so you can open the game again). Valkyr writes down every old setting before it changes it. So even after a crash or a power cut it is put back, at the latest the next time Valkyr starts. Nothing is ever put inside the game.

- **Always turn on for it:** open a game and flip this switch on the phone. From then on gaming mode starts with that game and stops with it. Until you remove the game from the list, Windows also keeps using the fast graphics card for it, and it has its own entry in NVIDIA's settings.
- **FPS in the game:** a small display over the game with FPS, 1% low, temperatures and load. **Ctrl+Alt+F** shows or hides it. Set the game to Borderless or Windowed: over a true full screen no display of this kind can be seen.
- **Does it help?** measures your game for 30 seconds without and 30 seconds with gaming mode and shows both numbers. If it makes no difference in your game, it says so. When a game is held back by the graphics card alone, there is often little to gain.
- **Most FPS:** the game no longer waits for the screen. More FPS, but the picture can tear and the PC gets hotter.
- **No phone at hand?** Click the logo in Valkyr's window on the PC, or right-click the icon near the clock and choose **Gaming mode**.

![The gaming window on the PC](pictures/pc-gaming.png)

In the window on the PC there is more: a list of what runs in the background, NVIDIA's settings for each game, the look of the display over the game, and **overclocking** for NVIDIA cards that allow it. Overclocking is off until you switch it on, asks for administrator rights, and never touches the voltage.

**You had Headroom?** It is a part of Valkyr now. Your settings and saved games move over by themselves.

### Shortcuts of your programs

![The page of Blender](pictures/app-page.png)

Valkyr knows **1,900 shortcuts of 80 programs**. Put a program on the deck, and it gets a page of its own:

- **Tap** its key: the program opens, and so does its page. Nothing opens by itself. When you use a program on the PC, only a small button for it appears at the top right of DECK.
- **Do you want its page to follow the PC?** Gear > **The keys of a program open**: when you tap it, by themselves for the programs you choose, or by themselves for all.
- **Change the page:** tap the pencil. Hide what you do not need, add your own shortcuts, put any of them on the deck.

**Your own shortcuts are found by themselves** in Fusion, VS Code (and Cursor, Windsurf, Kiro, Antigravity, Trae), Windows Terminal, KiCad and OBS Studio. For the other programs Valkyr has the standard Windows shortcuts. If you changed one there, change it here too.

<details><summary><b>All programs</b></summary>

- **3D and engineering:** Fusion, Blender, KiCad, Maya, 3ds Max, Cinema 4D, ZBrush, SketchUp, SOLIDWORKS, AutoCAD, Revit, FreeCAD, Slicer, Cura
- **Pictures and film:** Photoshop, Illustrator, Lightroom, InDesign, Premiere Pro, After Effects, DaVinci Resolve, CapCut, GIMP, Inkscape, Krita, Clip Studio Paint, Figma, Canva, Paint
- **Code and games:** VS Code, Cursor, Antigravity, Windsurf, Kiro, Trae, Visual Studio, JetBrains, Android Studio, Sublime Text, Notepad++, Arduino IDE, MATLAB, GitHub Desktop, Windows Terminal, Unity, Unreal Engine, Godot, Roblox Studio
- **Sound and streaming:** Voicemod, OBS Studio, Spotify, Audacity, FL Studio, Ableton Live, REAPER, VLC, MPC-HC, Steam, NVIDIA App
- **Talking:** Discord, Teams, Zoom, Slack, WhatsApp, Telegram
- **Browsers:** Chrome, Brave, Edge, Opera, Vivaldi, Firefox
- **Office:** Word, Excel, PowerPoint, Outlook, Notion, Obsidian, Notepad, Acrobat, File Explorer, Calculator

Blender and Fusion use the area under the mouse pointer, so leave the pointer over the picture.

</details>

**Voicemod:** its page shows your real voices and sounds with their pictures. Voicemod allows that only with a free key: tap **Get the voices** and follow the three steps. Without the key the page holds the shortcuts you set in Voicemod itself. This part was tested with a stand-in that speaks Voicemod's language, not yet with a real key.

### STATS: how the PC is doing

![Stats](pictures/stats.png)

Temperature, load, clock speed, power, memory in per cent, FPS, 1% low, network and disk. **Tap anything** to see its graph.

![What uses the memory](pictures/top-programs.png)

Then tap **Top programs** to see who uses the memory, the load, the FPS, the disk or the network. Tap a program to show it on the PC or to close it.

![Network](pictures/network.png)

The network page shows latency to the internet and to your router, jitter, lost packets, Wi-Fi strength, link speed and the way from the phone to the PC.

### MIXER: music and sound

![Mixer](pictures/mixer.png)

Volume for every program, microphone, and switching between speakers and headphones. The wave on the music line follows the real sound. Tap anywhere on the music for the big player:

![The big player](pictures/player.png)

The words of the song run along with the music when they are known. They come from the free, open collection [LRCLIB](https://lrclib.net), so not every song has them. You can switch this off: gear > Privacy.

### AGENTS: your AI agents

![Agents](pictures/agents.png)

Three groups, each with its own colour: **Working** (green), **Finished** (blue) and **Needs your input** (amber), live. Tap an agent and you see what it is doing right now, its steps, its sub-agents, the model, the tokens and how full its memory is.

![An agent asks something](pictures/agent-question.png)

When **Claude, Codex or Antigravity** asks something, the question comes to the phone, and you answer with a tap. You can also write the next prompt. This is off at first: tap **Switch on** on the page, once. Valkyr then adds itself to the settings of these three on your PC and keeps a copy of the old settings.

| | What you see | Answering questions | Writing prompts |
|---|---|---|---|
| **Claude** (app and terminal) | everything | yes | yes, also when the chat finished long ago. It only has to be open on the PC |
| **Codex** | everything | yes. Allow Valkyr's three hooks once in Codex: Settings > Hooks | for 10 minutes after a finished job, while the AGENTS page is open and nobody uses the PC. Otherwise the prompt waits |
| **Antigravity** | everything | yes, except "may I run this command?", which stays on the PC | like Codex |
| **Agents in a terminal** | work and tokens | through their terminal, while the AGENTS page is open | through their terminal |
| **Agents inside an editor** | work and mostly tokens | tap **On the PC** and use the PC screen | the same |

**Agents it knows (37):** Claude, Codex, Antigravity, Cursor, Gemini, Copilot, OpenCode, Windsurf, Cline, Roo Code, Kilo Code, Qwen Code, Kimi, Grok, Droid, Amp, Goose, Zed, Kiro, Junie, Augment, Aider, Devin, Trae, OpenHands, OpenClaw, Hermes, Crush, Mistral Vibe, Qoder, CodeBuddy, Command Code, ZCode, MiMo Code, Pi, Oh My Pi, Gajae Code.

**The limits:** Cursor, Zed, Windsurf and Kiro do not store how many tokens they used, so none are shown. Of Windsurf you only see that it is working. Trae's editor keeps its chats on its own servers, so only its terminal version can be shown. Agents inside WSL are not seen. Claude, Codex and Antigravity were tested with the real programs, most of the others with files in their format.

### LIGHTS: everything in one colour

![Lights](pictures/lights.png)

Pick a colour once and mouse, keyboard, lamps and strips all follow. Tap **Add more devices** to add yours. See [which lights work](#which-lights-work).

### CLOCK: a big clock

![Clock](pictures/clock.png)

Ten different clocks in the colour you like. Tap **FULL SCREEN** for the biggest one. With **ALWAYS-ON CLOCK AFTER** the phone turns into a clock by itself when nobody touches it. Tap it and your keys are back.

### Touchpad and keyboard

![Touchpad](pictures/pad.png)

Tap the **small mouse beside the name of your PC**. Move the mouse and type on the PC from the sofa.

### Your PC screen on the phone

Tap the **small screen icon to the left of the gear**. Choose what the phone should be:

![A copy or a second monitor](pictures/second-monitor.png)

**A copy of the PC screen:** you see the whole PC screen and can use it.

**A second monitor:** the PC gets one more monitor, and it is your phone. Programs that you open **on the phone** also open there: tap **Open** beside the picture, or start them with your finger from the taskbar or the desktop. What you open with the PC's own mouse stays on the PC's screen. You can also push a window over the right edge of the PC's screen.

The buttons beside the picture:

| Button | What it does |
|---|---|
| **Open** | Your programs. Tap one and it opens on the screen you see on the phone |
| **Finger** | Touch the picture as if the PC had a touch screen. Hold = right click. Tap the button again for **Mouse** (the picture is a touchpad) or **Watch** (touches do nothing). |
| **Zoom** | Make the picture bigger with two fingers |
| **Type** | Keyboard |
| **Options** | Copy or second monitor, 30, 60, 90 or 120 pictures a second, how big things are, other screen |
| **Close** | Stop |

**30, 60, 90 or 120 Hz:** more is smoother, but never more than your phone's own display can show. Under the choice the app says how many that is. Fewer save battery and Wi-Fi. If you set up the second monitor with version 1.3, Windows asks you once more before it can run at 90 or 120 Hz. Choose 90 or 120 and the app shows what to do.

The PC tells you when the phone shows its screen, and you can switch this off in Valkyr's window on the PC.

**The first time you choose "A second monitor"**, tap **Set it up** and say yes on the PC. Windows gives a PC one more monitor only when a driver for it is there. Valkyr fetches the free [Virtual Display Driver](https://github.com/VirtualDrivers/Virtual-Display-Driver) (0.2 MB, from GitHub), checks that it is exactly the right file, and Windows asks you before it is installed. The driver is on only while your phone is the monitor: about a second after you tap **Close**, the monitor is gone and your windows are back on the PC's screen. If only the Wi-Fi drops, it waits ten seconds for the phone. To take the driver off again: PC window > **Phone as a second screen**. It does not work on PCs with an ARM processor.

### Settings

Tap the gear. The colour and the metal of the panel, whether the logo starts gaming mode at once, names under the keys, dimming, a warning when the PC gets hot, how the touchpad feels, a lock with your fingerprint, saving your keys to a file, and **Disconnect** when the phone should leave the PC alone for a while.

### Change everything on the PC

![The keys in the window on the PC](pictures/pc-deck.png)

Click the Valkyr icon near the clock of Windows. In the window you can change nearly everything of the phone with mouse and keyboard, and the phone shows it at once. The phone has to be connected.

- **DECK:** click a key and give it a name, picture, colour and what it should do. Drag keys to move them, or drop them on a page's name. You can also drop a program or file from the Explorer on a place.
- **SHORTCUTS:** the shortcuts of your programs. Change them, add your own, or put one on a key.
- **PHONE:** colours, clock, screen, stats, touchpad and the other settings of the phone.

The lock and the pairing can only be changed on the phone itself.

### Phones and tablets

![On a tablet](pictures/tablet.png)

Works on Android 8 or newer, on small phones, big phones, foldables and tablets.

---

## Which lights work

Lamps and strips are found by themselves, over **Wi-Fi and Bluetooth**: **LIGHTS > Add more devices**. Wi-Fi lamps must be set up in their own app first and be on the same Wi-Fi as the phone.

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
| **Smart Life, Tuya, Wipro**, Syska, Halonix, Havells and others | Sign in once, and all your devices are there, [see below](#smart-life-tuya-and-wipro-sign-in-once) |
| **Bluetooth strips and lamps** (Lotus Lantern, duoCo Strip, HappyLighting, LED BLE, Magic Home, Triones, Govee and more) | Nothing. Close the strip's own app, tap the strip, and tell Valkyr which colour you see |
| **Alexa**: everything it knows | One routine for on and one for off, [see below](#alexa) |
| TP-Link Kasa | Nothing. Tapo and the newest Kasa devices work only through Alexa or Home Assistant |
| Anything else that has a web address | Choose **Something else: own web address** |
| Razer mouse | Nothing, it works by itself |
| HP Victus or OMEN laptop keyboard | On the phone tap **LIGHTS**, then **Switch on** beside **Laptop keyboard**, and click **Yes** on the PC, once. It is shown only on laptops |
| Other keyboards, mice, fans, memory | Install the free program [OpenRGB](https://openrgb.org), start its **SDK Server**. Valkyr finds it by itself |
| USB keyboard 258A:002A | Tap it on the LIGHTS page and agree. It knows 8 colours |

**What was really tried:** the Razer mouse was tested with a real one. The lamps, plugs, Bluetooth strips, Smart Life, Alexa, Home Assistant and OpenRGB were tested with small stand-in programs that speak the same language as the real devices, not with the real devices. The two keyboards are not confirmed yet. If yours does not work, please open an [issue](https://github.com/varaddorle007/valkyr/issues) and say which one it is.

### Smart Life, Tuya and Wipro: sign in once

These devices only listen to somebody who knows their secret key. Sign in once, and Valkyr fetches the keys of **all** your lamps, plugs and strips by itself. It is free and takes about 5 minutes. The PC helps with typing:

1. Is your lamp in the Wipro, Syska or Halonix app? Pair it with the app **Smart Life** instead. It is the same system, but only Smart Life lets you sign in here.
2. On the phone: **LIGHTS > Add more devices > Smart Life / Tuya / Wipro > Sign in**. The page shows the steps, and one button opens the right site on the PC.
3. On that site ([iot.tuya.com](https://iot.tuya.com)) make a free account, create a cloud project, and scan the square there with your Smart Life app.
4. Copy the project's **Access ID** and **Access Secret** on the PC, and tap the button on the phone that takes them over. Done: tap the devices you want.

The keys stay on your phone, encrypted. **The lamp does not show up at all?** Then it is not on your Wi-Fi yet. If Valkyr says **Waits to be set up**, tap it and follow the two steps. Tuya's free access ends after a month and can be renewed there for free. Lamps on your own Wi-Fi keep working without it.

### Alexa

Alexa takes no orders from other apps. But the free skill [Voice Monkey](https://voicemonkey.io) may start your Alexa **routines**, and a routine can switch everything Alexa knows: lamps, plugs, fans, TVs, music. **LIGHTS > Add more devices > Alexa routines** shows the steps. The free plan has 3 routines and 200 starts a month. A routine switches things on and off, it does not follow the colour.

---

## Does it slow the PC down?

No. The phone does the drawing, the graphs and the lamps. The PC part only measures what the phone is showing at that moment, and it shuts its working part completely when the phone leaves.

![Connected](pictures/pc-window.png)

Measured on a laptop with a Ryzen 7 7840HS (all 16 threads = 100 %):

| | Processor | Memory (RAM) |
|---|---|---|
| Phone not connected | 0.00 % | 1 to 3 MB |
| DECK, without music | 0.01 % | 3 MB in use, 32 MB reserved |
| DECK with the music wave | 0.03 % | 32 MB reserved, up to 53 MB in use right after connecting |
| STATS and its lists | 0.00 to 0.08 % | 9 to 13 MB in use, 35 MB reserved |
| MIXER, CLOCK | 0.00 to 0.08 % | 12 to 17 MB in use, 36 MB reserved |
| AGENTS, with 30 agents | 0.2 % | 15 to 28 MB in use, 38 MB reserved |
| Phone shows the whole PC screen, video playing | 0.4 % | about 70 MB, and 5 to 6 % of the graphics card |
| The same at 30, 60, 90 or 120 pictures a second, a small moving thing on the screen | 0.1 to 0.4 % | about 170 MB reserved |
| Phone is a second monitor | 0.1 to 0.3 % | about 120 MB reserved |
| Valkyr's own window is open | 0.0 to 0.1 % more | 15 to 20 MB more |
| Gaming mode is on and waits for a game | 0.01 % more | 7 MB more reserved |
| Gaming mode in a game | 0.03 to 0.05 % more | 36 MB more reserved |
| The gaming window is open on the PC | about 0.1 % more | about 60 MB more reserved |

The window and gaming mode are separate parts. When you do not need them, they are gone from the memory completely, and Valkyr keeps running. If you want the FPS display in every game, also without gaming mode, one part of about 12 MB stays: gaming window > **OVERLAY**.

## Is it safe?

- Phone and PC talk **directly** to each other in your own Wi-Fi. There is no server and no account, and nothing is collected.
- Everything between them is encrypted (AES-256). Every connection makes its own new key, so an old recording cannot be opened later.
- A new phone gets in only after somebody at the PC says **Yes, the same number**. The phone answers only to the PC it was paired with, and only inside the home network.
- The keys lie in the phone's protected key store and in Windows' own. Songs, agents' texts and the picture of the PC are only shown, never saved.
- If you sign in to Smart Life or Alexa, the phone talks to Tuya or Voice Monkey about these devices, and only then.
- **Only two things go to the internet by themselves**, and you can switch off both:
  - **Lyrics:** while the big player is open, the phone asks lrclib.net for the words of the song. It sends the title, artist, album and length, nothing else. Off: gear > Privacy.
  - **Latency:** one tiny echo every 2 seconds to 1.1.1.1 (or 8.8.8.8), only while STATS is open. It holds no data of yours. Off: gear > Stats.
- Valkyr opens no door in the Windows firewall and needs no administrator rights. Only three things ask for them, and only if you want them: the laptop keyboard colours, the second monitor and overclocking.
- **On the phone** (gear > Privacy) you can lock the app with your fingerprint, forbid pictures of its screen, and delete everything.
- Whoever holds your paired phone can use your PC. If you lose it: PC window > **Forget all phones**.

---

## If something does not work

| What you see | What to do |
|---|---|
| The phone stays on **Ready to pair** | Is Valkyr open on the PC? Click **Pair a phone** there. Are both on the same Wi-Fi? Guest Wi-Fi often stops devices from seeing each other. |
| The phone does not find the PC any more | Close the app and open it again. If you use a VPN on the phone, switch it off. |
| I cannot find the PC window | Click the Valkyr icon near the clock. It may be behind the small arrow **^**. Or double-click Valkyr.exe again. |
| **The PC needs the new version**, or the phone stays on "Looking for" after an update | Phone and PC must both have the newest version. Download both again. |
| No FPS, and the lists under **FPS** and **Network** stay empty | FPS appears only while a game or program in front is drawing new pictures. If it never appears, Windows does not allow it yet: [see below](#fps-and-network-lists-stay-empty). |
| An agent does not show up | It appears after its first message. Agents inside WSL are not seen. |
| Gaming mode is on and FPS stay the same | Tap **Does it help?** to be sure. A limit inside the game, V-Sync or the graphics card itself may hold it back. The page says so when it sees it. |
| No processor temperature | Windows gives this number to normal programs only on PCs with an AMD processor and AMD's graphics driver. On Intel it stays empty. |
| Touches do nothing in one program | It runs as administrator. Windows does not let normal programs press keys there. |
| A film is black on the phone | Netflix and others protect their picture. Valkyr cannot show it. |
| The PC screen on the phone is slow or jumps | Go closer to the router or use its 5 GHz Wi-Fi. In **Options** choose **30 Hz**. |
| A program opens on the PC's screen and not on the phone | Open it on the phone: with **Open** beside the picture or with your finger. Some programs put themselves back where they were last time. Push those over once with the mouse. |
| The big player shows no lyrics | Not every song is in the free collection. The phone also needs internet, and the switch in gear > Privacy must be on. |
| **Press Windows+P on the PC and choose "Extend"** | Windows switched the second monitor on but shows nothing on it. Do what it says, once. |
| A Bluetooth strip is not found | Switch it on, come close, and close its own app on every phone. It listens to one phone at a time. |
| A lamp is not found | Look in the [list](#which-lights-work) for what it needs first. It must be on the same Wi-Fi as the phone. |

### FPS and network lists stay empty

Windows lets only some users see these numbers. To become one of them, do this once:

1. Right-click the **Start** button and choose **Terminal (Admin)** (or **PowerShell (Admin)**). Say yes.
2. Paste this line and press Enter:

   ```powershell
   Add-LocalGroupMember -SID S-1-5-32-559 -Member "$env:USERDOMAIN\$env:USERNAME"
   ```
3. Restart the PC.

This adds you to the Windows group *Performance Log Users*. Everything else in Valkyr works without it.

### Remove Valkyr

Switch gaming mode off, and in the PC window switch off everything you switched on under **Settings**. Right-click the icon near the clock, choose **Exit**, and delete Valkyr.exe. Its settings are in `%LOCALAPPDATA%\Valkyr`. On the phone, uninstall the app like any other.

**Needs:** 64-bit Windows 10 or 11 (tested on 11), and Android 8 or newer (tested on a Vivo V20 with Android 13 and on virtual phones and tablets with Android 16). Bluetooth lights need Android's permission for nearby devices, which the app asks for when you look for them.

---

## For people who write code

| Folder | What is in it |
|---|---|
| `pc/` | The Windows program, C++ with nothing but Windows itself. `pc\build.bat` builds it with Microsoft's Build Tools; set your paths in `pc\env.bat`. |
| `phone/` | The Android app, plain Java, no Gradle and no libraries. `bash phone/build.sh` builds it with the Android SDK. The first build makes its own signing key. |
| `tests/` | Stand-in phone, lamps and OpenRGB for trying things without the real devices. `pc\build.bat test` makes a test build that only talks to this PC. |

How it works: the phone listens (TCP 47815, UDP 47816) and the PC connects to it, so the Windows firewall never has to open. Pairing compares a six-digit number on both screens, and after that everything is encrypted. The PC screen goes to the phone as H.264 made by the graphics card, and only when something on it changes.

### Thanks

Light languages were learned from [OpenRazer](https://github.com/openrazer/openrazer), [TinyTuya](https://github.com/jasonacox/tinytuya), [OpenRGB](https://gitlab.com/CalcProgrammer1/OpenRGB), [OmenMon](https://github.com/OmenMon/OmenMon), the [HP keyboard patch for Linux](https://lkml.indiana.edu/2605.2/02372.html) [redragon-control-center](https://github.com/ehyenmanft/redragon-control-center), [elkbledom](https://github.com/dave-code-ruiz/elkbledom), [led-ble](https://github.com/Bluetooth-Devices/led-ble), [bj_led](https://github.com/8none1/bj_led), [lednetwf_ble](https://github.com/8none1/lednetwf_ble), [govee_ble_lights](https://github.com/Beshelmek/govee_ble_lights) and [notes on the SP110E](https://gist.github.com/RufusVS/31e6d3de958e6a6357463bf79ff44556). The second monitor uses the [Virtual Display Driver](https://github.com/VirtualDrivers/Virtual-Display-Driver) (MIT License), which is fetched from its own page and is not part of Valkyr. The idea for AGENTS comes from Canopy by Nguyễn Thành Đạt. Letters: Roboto Flex (SIL Open Font License). Symbols: Google Material Icons (Apache License 2.0). Pictures of the agents: [LobeHub Icons](https://github.com/lobehub/lobe-icons), [tokscale](https://github.com/junhoyeo/tokscale) and Canopy (MIT License). The licences are in [`licenses/`](licenses).

The logos and names of programs, agents and devices belong to their makers. Valkyr is not made or approved by any of them.

**Created by [Varad Dorle](https://github.com/varaddorle007).** Written with Claude.
