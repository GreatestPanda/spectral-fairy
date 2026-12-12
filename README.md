# Spectral Fairy — FPV kamikaze familiar for Skyrim (Steam Deck)

Three Conjuration spells (20 magicka each) that summon a spectral drone:
**Fire Fairy** explodes on impact (500 damage), **Ice Fairy** shoots ice spikes from your radio's
SD switch, and **Lightning Fairy** teleports you to wherever it strikes.
Each flight lasts up to 300 s, shown on a gauge under the compass. Your view switches to its FPV camera,
you fly it in acro mode with a real ELRS/EdgeTX radio (USB or Bluetooth), and it bursts into a
fireball on whatever it hits.

- **Flight model:** Uncrashed-style acro physics written from scratch (not Uncrashed's code):
  Betaflight rates (RC rate / super rate / expo), motor spool lag, thrust-to-weight, gravity,
  per-axis quadratic drag, camera uptilt. You can copy your rates from Betaflight or Uncrashed into the INI.
- **Input:** any HID joystick: an EdgeTX radio in *USB Joystick* mode, or an ELRS TX module in
  *BLE Joystick* mode. The Steam Deck's own sticks work as a fallback (Mode 2).
- **Kamikaze:** detonates on contact (with the world or a creature's body) or from a detonate switch.
  It fades out with no explosion on abort, after 90 s, or beyond 400 m.

> **Status:** the flight model passes its unit tests (`tests/flight_test.cpp`), and the spell
> plugin's record layout passes a structure check. The SKSE plugin has **not** been compiled
> or run in-game yet. See *First-flight checklist* below for the parts most likely to need adjusting.

---

## 1. Build the DLL (no Windows PC needed)

1. Create a GitHub repository and push this folder to it.
2. Open **Actions → build**. The workflow runs the flight tests, generates `SpectralFairy.esp`,
   compiles `SpectralFairy.dll`, and uploads a **SpectralFairy** artifact holding the `dist/` folder.

On Windows, you can build it yourself with Visual Studio 2022 and vcpkg:
```
set VCPKG_ROOT=C:\path\to\vcpkg
python tools\make_esp.py dist\SpectralFairy.esp
cmake --preset release && cmake --build --preset release
```

## 2. Install on the Steam Deck

Every push to `main` publishes a public **latest** release. On the Deck, in **Desktop Mode**, open **Konsole** and run:

```
curl -fsSL https://raw.githubusercontent.com/GreatestPanda/spectral-fairy/main/tools/install-steamdeck.sh | bash
```

The installer finds Skyrim (internal drive or SD card), installs the mod, enables `SpectralFairy.esp`,
makes Steam's Play button start SKSE, and tells you if anything is missing. You install two things yourself in a browser:

1. **SKSE64**: the **Steam** Anniversary Edition build for your game version (Steam is on 1.7.104 → SKSE 2.3.1,
   linked from skse.silverlock.org to Nexus Mods). Not the GOG build.
   Copy `skse64_loader.exe` and the `skse64_*.dll` files into the game folder the installer prints.
2. **Address Library for SKSE Plugins** (Nexus Mods): the Anniversary Edition file covering your game version.
   Copy `versionlib-1-7-104-0.bin` (for 1.7.104) into `Data/SKSE/Plugins/`. The installer tells you the exact name.

Run the installer again after that, and again whenever you want the newest build. Your INI edits are kept.

## 3. Connect the radio

### USB
1. On the radio (EdgeTX), connect the USB cable and choose **USB Joystick (HID)**.
2. To check that the Deck sees it, run this in Konsole: `cat /proc/bus/input/devices | grep -i -A3 joystick`.
3. Default mapping for EdgeTX classic joystick mode with AETR channel order:

   | Channel | Axis | Function |
   |---|---|---|
   | CH1 | X (0) | Roll |
   | CH2 | Y (1) | Pitch (inverted) |
   | CH3 | Z (2) | Throttle |
   | CH4 | R (3) | Yaw |
   | CH5 | U (4) | (free, e.g. `ArmSwitch = axis:4`) |
   | CH6 | V (5) | Detonate (`DetonateSwitch = axis:5`) |

   In the model's mixer, assign a switch to CH6 so you have a detonate switch.

### Bluetooth (ELRS BLE Joystick)
1. You need an ESP32-based ELRS TX module, internal or external. Open the **ExpressLRS Lua script**
   and select **BLE Joystick**. The module then shows up as a Bluetooth gamepad.
   It does not transmit to receivers in this mode.
2. Pair it in the Deck's Bluetooth settings.
3. Its axis order can differ from USB mode. Set `DebugInput = 1`, cast the spell, and move each
   stick and switch to see which axis moves, then set the axis numbers in the INI.

## 4. Flying

1. Equip **Spectral Fairy** (Conjuration) and cast it. Your view jumps to the fairy,
   which hovers in place.
2. **Pull the throttle all the way down to arm.** With `ArmSwitch` set, also flip the switch.
3. Fly. To detonate, crash into something, pass close to an NPC, or flip the detonate switch.
   Abort (`AbortSwitch`, or LB on the gamepad) makes the fairy fade with no explosion.
4. Your body stays where you cast the spell and can still be attacked, so cast from cover.

The explosion is the vanilla **Fireball** spell cast from the impact point, credited to you.
You can change it with `PayloadSpell` (Plugin|FormID).

## 5. SlowBlink — where the spell comes from

The first time you walk into the **Riverwood** area (usually coming down the road from Helgen),
a camp appears **just outside the village, beside the road**: a campfire, a cooking spit,
and **SlowBlink**, a Khajiit wizard studying the wild fae of these hills. He makes spells in the hope of
being admitted to the College of Winterhold. Talk to him and he teaches you **Spectral Fairy**.

- He is essential, unaggressive, and dressed in apprentice robes.
- His face and voice are borrowed from Ma'dran (vanilla) so he has proper FaceGen and Khajiit
  voice lines. A custom face needs the Creation Kit (see *Next steps*).
- His story is shown in a message box when you first talk to him; the generic Khajiit greeting plays too.
- The camp goes at a fixed spot just outside Riverwood (`PlaceAt = 19603.36, -47322.13`).
- The camp is placed once and saved with your game. Tweak it in `[SlowBlink]` in the INI
  (distance, left/right offset, an exact `PlaceAt` spot, robe, campfire/spit overrides).
- **Already been to Riverwood?** He still appears: the camp is placed the first time you arrive
  there *with the mod installed*. Walk out of town and back in if you loaded a save inside it.
  Or set `GiveSpellOnLoad = 1` to skip him.

## 6. Tuning

| What | Where |
|---|---|
| Rates (feel) | `[Rates]`: same numbers as Betaflight or Uncrashed |
| Punch / top speed | `MaxThrustN`, `MassKg`, `DragForward` |
| Floaty vs locked-in | `RateResponse` (lower is snappier), `MotorResponse` |
| Camera angle | `CameraUptiltDeg` |
| Range / flight time | `MaxRangeMeters`, `MaxFlightSeconds` |

## 7. First-flight checklist

These are the parts most likely to need adjusting on the first test:

- **Camera mirrored.** If yawing right turns the view left, set `[Camera] InvertCameraQuat = 1`.
  This setting covers Gamebryo's rotation handedness, which can't be confirmed without running the game.
- **No radio found.** Open `SpectralFairy.log` in
  `.../compatdata/489830/pfx/drive_c/users/steamuser/Documents/My Games/Skyrim Special Edition/SKSE/`.
  It lists every joystick the game can see. Set `JoystickIndex` to the right one.
  If the radio isn't listed at all, try **Properties → Controller → Disable Steam Input** for Skyrim.
  Note that this also changes how the Deck's own controls work in the game.
- **Explosion goes the wrong way or doesn't happen.** The payload is cast from a hidden marker
  that faces the impact point. If fireballs fly off instead of exploding, the marker's pitch sign
  in `Drone.cpp` (`Detonate`) needs flipping.
- **Gamepad fallback.** The Deck's buttons still reach Skyrim while you fly. Use it for testing;
  a radio is the real setup.

## 8. Project layout

```
src/FlightModel.*   acro physics (pure C++, unit tested)
src/Input.*         winmm joystick + XInput fallback
src/Drone.*         free-camera hook, collision ray casts, body contact, detonation
src/Encounter.*     SlowBlink: camp placement outside Riverwood, teaching the spell
src/Plugin.cpp      SKSE entry, spell-cast event
src/Config.*        INI loader
tools/make_esp.py   generates SpectralFairy.esp (GLOB, MGEF, SPEL, NPC_; ESL-flagged) without the Creation Kit
tests/              flight model tests (g++ -std=c++20 -Isrc tests/flight_test.cpp src/FlightModel.cpp)
```

## Sharing it

Skyrim Special Edition has no Steam Workshop, and Bethesda's Creations can't contain SKSE DLLs.
Share the `dist/` folder on Nexus Mods instead, with SKSE64 and Address Library listed as requirements.
