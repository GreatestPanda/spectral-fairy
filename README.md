# Spectral Fairy — FPV fairy spells for Skyrim

Fly a spectral fairy through Skyrim like an FPV drone, with a real **ExpressLRS / EdgeTX radio**
(USB or Bluetooth) and Uncrashed-style acro physics. Works on **Steam Deck** and **Windows**.

| Spell | What it does |
|---|---|
| **Fire Fairy** | Kamikaze. Explodes on contact for **500 damage** (10× a Fire Rune). |
| **Ice Fairy** | Fires **Ice Spike** projectiles from your radio's SD switch, free and unlimited. |
| **Lightning Fairy** | *You* are the fairy: your hidden character flies with it (the world loads around you), and you land wherever it strikes or when you flip the detonate switch. No fall damage. |

- All three are Conjuration spells, **free to cast**, with **unlimited** flight time and range.
- **Acro flight model:** Betaflight rates (copy yours from Betaflight or Uncrashed), thrust, drag,
  motor lag and camera uptilt.
- **The fairy has a body** the world reacts to. Enemies shoot or chase it, creatures that can't reach
  it just stare, and wildlife responds. Whatever its ice spikes hit turns on the fairy. It's
  **invincible**: only contact ends a flight. You never see it yourself.
- **HUD in Skyrim's style:** the fairy's name under the compass (coloured per spell), live
  **stick gimbals** so people watching can see your inputs, and a small *SlowBlinkFPV* tag.
- **Calibration wizard:** maps any radio on your first cast, with no config editing.
- Triggers on **contact only**: terrain, buildings, trees, props, water or a creature's body.

> **Status:** early and actively developed. Built for **Skyrim 1.7.104 (Steam)**.
> Use the newest build from [Releases](../../releases/latest).

---

## Requirements

| What | Where | Notes |
|---|---|---|
| Skyrim Special Edition / Anniversary Edition, **Steam**, game version **1.7.104** | Steam | GOG and older game versions aren't supported by current builds |
| **SKSE64 2.3.1** (Steam AE build) | [skse.silverlock.org](https://skse.silverlock.org) → links to Nexus | Use the **Steam** build, not the GOG one |
| **Address Library for SKSE Plugins**, *All in One (1.7.104.0)* | [Nexus Mods 32444](https://www.nexusmods.com/skyrimspecialedition/mods/32444) | Free Nexus account, **Manual download** |
| An ELRS / EdgeTX radio | USB cable, or an ESP32-based ELRS TX module for Bluetooth | See [Connect your radio](#connect-your-radio) |

---

## Install on Steam Deck

Do the setup in **Desktop Mode** (Steam button → Power → Switch to Desktop). You play in **Gaming Mode** as normal afterwards.

1. **Run Skyrim once** from Steam, to the main menu, then quit. This creates its folders.
2. **SKSE:** download it (Manual download) and extract it in `~/Downloads`. Then copy it in with Konsole.
   Change `skse64_2_03_01` if your folder is named differently.
   ```
   G="$HOME/.local/share/Steam/steamapps/common/Skyrim Special Edition"
   S="$HOME/Downloads/skse64_2_03_01"
   cp "$S/skse64_1_7_104.dll" "$S/skse64_loader.exe" "$G/" && cp -r "$S/Data/." "$G/Data/" && echo "SKSE copied"
   ```
3. **Address Library:** download *All in One (1.7.104.0)* (Manual download) and extract it in `~/Downloads`. Then:
   ```
   G="$HOME/.local/share/Steam/steamapps/common/Skyrim Special Edition"
   mkdir -p "$G/Data/SKSE/Plugins" && find ~/Downloads -name 'versionlib-*.bin' -exec cp {} "$G/Data/SKSE/Plugins/" \; -print
   ```
4. **Spectral Fairy:** run the installer in Konsole:
   ```
   curl -fsSL https://raw.githubusercontent.com/GreatestPanda/spectral-fairy/main/tools/install-steamdeck.sh | bash
   ```
   It finds Skyrim (internal drive or SD card), installs the mod, enables the plugin, makes Steam's **Play**
   button start SKSE, and checks SKSE and Address Library. Every line should end in a green ✓.
5. Switch to **Gaming Mode** and press **Play**.

Deck tips:
- `.local` is a hidden folder. In Dolphin, press **Ctrl+H** to show it. Konsole commands work either way.
- Open Skyrim's console in Gaming Mode with **Steam + X** (on-screen keyboard, `~` key).
- If Steam updates Skyrim or you verify its files, run the installer again. A game *version* change also
  needs a matching SKSE, Address Library and mod build.

---

## Install on Windows

### Option A: one-line installer (no mod manager)
1. Install **SKSE**: from the archive, copy `skse64_loader.exe`, `skse64_1_7_104.dll` and the `Data` folder into
   your Skyrim folder (e.g. `C:\Program Files (x86)\Steam\steamapps\common\Skyrim Special Edition`).
2. Install **Address Library**: copy `versionlib-1-7-104-0.bin` into `Skyrim Special Edition\Data\SKSE\Plugins\`.
3. Open **PowerShell** and run:
   ```
   irm https://raw.githubusercontent.com/GreatestPanda/spectral-fairy/main/tools/install-windows.ps1 | iex
   ```
   It finds Skyrim in your Steam libraries, installs the mod, enables the plugin, checks SKSE and
   Address Library, and adds a **"Skyrim (SKSE)"** desktop shortcut.
4. **Start the game from that shortcut** (or `skse64_loader.exe`). The normal Steam Play button
   doesn't load SKSE on Windows.

### Option B: Mod Organizer 2 or Vortex
1. Install SKSE and Address Library the way you normally do.
2. Download **SpectralFairy.zip** from [Releases](../../releases/latest).
3. In MO2: *Install a new mod from an archive* → pick the zip. In Vortex: drag the zip into the Mods page.
4. Enable it, make sure `SpectralFairy.esp` is ticked, and launch through **SKSE** from your manager.

### Option C: manual
Extract `SpectralFairy.zip` into `Skyrim Special Edition\Data\`, so you get `Data\SpectralFairy.esp` and
`Data\SKSE\Plugins\SpectralFairy.dll` / `.ini`. Then enable `SpectralFairy.esp` in the game's Mods menu or
in `%LOCALAPPDATA%\Skyrim Special Edition\Plugins.txt` (line `*SpectralFairy.esp`).

---

## Connect your radio

The mod reads any HID joystick and finds an ExpressLRS/EdgeTX radio by name. The Steam Deck's own
controller and Xbox pads are always ignored, so your normal controls keep working for regular play.

**USB (EdgeTX):** plug the radio in and choose **USB Joystick (HID)** on the radio.

**Bluetooth (ELRS BLE Joystick):** needs an ESP32-based ELRS TX module. In the ExpressLRS Lua script,
choose **BLE Joystick**. The module doesn't transmit to receivers in this mode. Then pair
**"ExpressLRS Joystick"**:
- **Steam Deck:** Desktop Mode → Bluetooth settings. Check it's seen with
  `grep -i -A4 expresslrs /proc/bus/input/devices`.
- **Windows:** Settings → Bluetooth & devices → Add device.

---

## First flight: calibration

1. Open **Magic → Conjuration** (the spells are added when a save loads) and equip a fairy.
2. Cast it. **The first time, a calibration wizard runs** while the fairy holds still. Follow the prompts:
   throttle down, throttle up, left stick right, right stick forward, right stick right, then flip **SD**
   (ice spikes) and your **detonate/teleport** switch. Wait about 7 s at a switch step to skip it.
3. "Radio calibrated. Fly!" means the flight starts immediately, **armed**, so have some throttle ready.

The calibration is saved to `SpectralFairy_Calibration.ini`, which updates never overwrite.
To redo it, set `Calibrate = 1` in `SpectralFairy.ini`.

### Controls while flying (Mode 2)
| Input | Action |
|---|---|
| Left stick ↑↓ | Throttle |
| Left stick ←→ | Yaw |
| Right stick ↑↓ | Pitch |
| Right stick ←→ | Roll |
| SD switch | Ice Fairy: fire ice spikes |
| Detonate switch | Fire Fairy: explode now · Lightning Fairy: teleport to the fairy now |

A flight ends on contact or on your detonate switch.
Your body stays where you cast, so cast from somewhere safe.

---

## Settings

`Data/SKSE/Plugins/SpectralFairy.ini`. Highlights:

| Section | Key | Default | What |
|---|---|---|---|
| `[Input]` | `Calibrate` | 0 | 1 = run the wizard on the next cast |
| `[Input]` | `DebugInput` | 0 | 1 = show raw axis values on screen |
| `[Rates]` | `RollRcRate` … `YawExpo` | 1.0 / 0.70 / 0.0 | Betaflight rates |
| `[Quad]` | `MaxThrustN`, `MassKg`, `Drag*`, `CameraUptiltDeg` | 5" freestyle | Flight feel |
| `[Spell]` | `MaxFlightSeconds` | 0 | 0 = unlimited (set a number for a timed flight with a gauge) |
| `[Spell]` | `MaxRangeMeters` | 0 | 0 = unlimited |
| `[Spell]` | `ExplosionDamage` | 500 | Fire Fairy blast |
| `[Spell]` | `FireRate` | 4 | Ice spikes per second |
| `[Spell]` | `GiveSpellOnLoad` | 1 | Add the spells when a save loads |
| `[Fairy]` | `Physical` | 1 | 0 = no body (camera only) |
| `[Fairy]` | `Invincible` | 1 | 0 = fairy can be killed (`Health`, `GraceSeconds` apply, red bar shown) |
| `[Camera]` | `ShowSticks` | 1 | Stick gimbals on screen |

---

## Troubleshooting

**Log file**
- Steam Deck: `~/.local/share/Steam/steamapps/compatdata/489830/pfx/drive_c/users/steamuser/Documents/My Games/Skyrim Special Edition/SKSE/SpectralFairy.log`
- Windows: `Documents\My Games\Skyrim Special Edition\SKSE\SpectralFairy.log`

| Problem | Fix |
|---|---|
| Crash while loading, or nothing happens | SKSE or Address Library doesn't match your game version (check the installer's output) |
| "No radio found" when casting | Connect the radio first (USB Joystick mode or BLE paired), then cast again |
| Sticks wrong or reversed | Set `Calibrate = 1` and redo the wizard |
| Fairy ends for no visible reason | Run `grep Impact` on the log: each impact logs what it hit |
| View mirrored | `[Camera] InvertCameraQuat = 1` |

Collisions only exist where the world is loaded, roughly 100–150 m around your character.
Beyond that the fairy can keep flying, but distant objects may not be solid yet.

---

## Known limitations / planned
- The view follows the fairy's pitch and yaw, but **not roll** yet.
- The fairy's body is a tiny summoned Flame Atronach for all three spells. A proper fairy look is planned.
- **SlowBlink**, the Khajiit wizard who teaches the spells near Riverwood, is written but disabled
  (`[SlowBlink] Enabled = 0`) while the encounter is reworked.

---

## Building from source

Push to GitHub and the **Actions** workflow builds everything on Windows. It runs the flight-model tests,
generates `SpectralFairy.esp`, compiles `SpectralFairy.dll` (CommonLibSSE-NG via
[alandtse/CommonLibVR](https://github.com/alandtse/CommonLibVR) v20, which supports 1.7.104) and publishes
the **latest** release. Cached builds take a few minutes.

Locally on Windows (Visual Studio 2022 + vcpkg):
```
set VCPKG_ROOT=C:\path\to\vcpkg
python tools\make_esp.py dist\SpectralFairy.esp
cmake --preset release && cmake --build --preset release
```

```
src/FlightModel.*   acro physics (pure C++, unit tested: tests/flight_test.cpp)
src/Input.*         DirectInput radio input (+ optional XInput fallback)
src/Drone.*         camera takeover, fairy body, impacts, spells, calibration wizard
src/Overlay.*       Dear ImGui HUD: gauge, health, stick gimbals, prompts
src/Encounter.*     SlowBlink (disabled)
src/Plugin.cpp      SKSE entry, spell-cast events
src/Config.*        INI + calibration file
tools/make_esp.py   generates SpectralFairy.esp (no Creation Kit needed)
tools/install-steamdeck.sh / install-windows.ps1   installers
```

## Sharing
Skyrim Special Edition has no Steam Workshop, and Bethesda's Creations can't contain SKSE plugins.
To share the mod, link this repo's Releases or upload `SpectralFairy.zip` to Nexus Mods, listing SKSE64
and Address Library as requirements.
