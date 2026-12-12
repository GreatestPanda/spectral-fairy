#!/usr/bin/env bash
# Spectral Fairy installer for Steam Deck (SteamOS, Desktop Mode).
#
# Run in Konsole:
#   curl -fsSL https://raw.githubusercontent.com/GreatestPanda/spectral-fairy/main/tools/install-steamdeck.sh | bash
#
# What it does:
#   1. Finds Skyrim Special Edition (internal drive or SD card)
#   2. Downloads the latest Spectral Fairy build and copies it into Data/
#   3. Enables SpectralFairy.esp in Plugins.txt
#   4. If SKSE is installed, makes Steam launch the game through SKSE
#   5. Checks for Address Library and tells you anything still missing
# Run it again any time to update to the newest build.
set -euo pipefail

APPID=489830
RELEASE_URL="${SF_URL:-https://github.com/GreatestPanda/spectral-fairy/releases/latest/download/SpectralFairy.zip}"

say()  { printf '\033[1;36m==>\033[0m %s\n' "$*"; }
ok()   { printf '\033[1;32m  ✓\033[0m %s\n' "$*"; }
warn() { printf '\033[1;33m  !\033[0m %s\n' "$*"; }
die()  { printf '\033[1;31m  ✗ %s\033[0m\n' "$*"; exit 1; }

# --- 1. find the game -------------------------------------------------------
say "Looking for Skyrim Special Edition"
STEAM_ROOT="$HOME/.local/share/Steam"
LIBS=("$STEAM_ROOT")
if [[ -f "$STEAM_ROOT/steamapps/libraryfolders.vdf" ]]; then
	while IFS= read -r p; do LIBS+=("$p"); done < <(grep -oP '"path"\s+"\K[^"]+' "$STEAM_ROOT/steamapps/libraryfolders.vdf")
fi
LIB=""
for l in "${LIBS[@]}"; do
	if [[ -f "$l/steamapps/common/Skyrim Special Edition/SkyrimSE.exe" ]]; then LIB="$l"; break; fi
done
[[ -n "$LIB" ]] || die "Skyrim Special Edition not found. Install it in Steam first."
GAME="$LIB/steamapps/common/Skyrim Special Edition"
DATA="$GAME/Data"
PFX="$LIB/steamapps/compatdata/$APPID/pfx"
ok "Game: $GAME"

# --- 2. download + copy the mod --------------------------------------------
say "Downloading the latest Spectral Fairy build"
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
curl -fL --progress-bar "$RELEASE_URL" -o "$TMP/SpectralFairy.zip" || die "Download failed. Is the Deck online?"
python3 - "$TMP/SpectralFairy.zip" "$DATA" <<'PY'
import sys, zipfile, os
zf, dest = sys.argv[1], sys.argv[2]
with zipfile.ZipFile(zf) as z:
    for name in z.namelist():
        if name.endswith('/'):
            continue
        out = os.path.join(dest, *name.split('/'))
        os.makedirs(os.path.dirname(out), exist_ok=True)
        if name.endswith('.ini') and os.path.exists(out):
            # keep the user's tuned settings; drop the new defaults beside them
            out += '.new'
        with z.open(name) as src, open(out, 'wb') as dst:
            dst.write(src.read())
        print('   ', os.path.relpath(out, dest))
PY
ok "Installed into Data/"
[[ -f "$DATA/SKSE/Plugins/SpectralFairy.ini.new" ]] && warn "Kept your existing SpectralFairy.ini (new defaults saved as SpectralFairy.ini.new)"

# --- 3. enable the plugin ---------------------------------------------------
say "Enabling SpectralFairy.esp"
LOCAL="$PFX/drive_c/users/steamuser/AppData/Local/Skyrim Special Edition"
if [[ -d "$PFX" ]]; then
	mkdir -p "$LOCAL"
	PLUGINS="$LOCAL/Plugins.txt"
	touch "$PLUGINS"
	if grep -qi '^\*\?SpectralFairy\.esp' "$PLUGINS"; then
		sed -i 's/^SpectralFairy\.esp/*SpectralFairy.esp/I' "$PLUGINS"
	else
		printf '*SpectralFairy.esp\r\n' >> "$PLUGINS"
	fi
	ok "Plugins.txt updated"
else
	warn "Launch Skyrim once from Steam (to create its Proton folder), then run this again."
fi

# --- 4. SKSE ---------------------------------------------------------------
say "Checking SKSE"
MISSING=0
if [[ -f "$GAME/skse64_loader.exe" ]]; then
	ok "SKSE found: $(cd "$GAME" && ls skse64_1_*.dll 2>/dev/null | tr '\n' ' ')"
	LAUNCHER="$GAME/SkyrimSELauncher.exe"
	if cmp -s "$GAME/skse64_loader.exe" "$LAUNCHER"; then
		ok "Steam already launches Skyrim through SKSE"
	else
		[[ -f "$LAUNCHER.original" ]] || cp "$LAUNCHER" "$LAUNCHER.original"
		cp "$GAME/skse64_loader.exe" "$LAUNCHER"
		ok "Steam's Play button now starts SKSE (original saved as SkyrimSELauncher.exe.original)"
	fi
else
	MISSING=1
	warn "SKSE is not installed."
	warn "  1. In a browser, open https://skse.silverlock.org"
	warn "  2. Download 'Current Anniversary Edition build' (for game version 1.6.1170)"
	warn "  3. Open the .7z in Dolphin/Ark and copy skse64_loader.exe and the skse64_*.dll files into:"
	warn "     $GAME"
	warn "  4. Run this installer again"
fi

# --- 5. Address Library ----------------------------------------------------
say "Checking Address Library for SKSE Plugins"
if compgen -G "$DATA/SKSE/Plugins/versionlib-*.bin" >/dev/null || compgen -G "$DATA/SKSE/Plugins/version-*.bin" >/dev/null; then
	ok "Address Library found"
else
	MISSING=1
	warn "Address Library is not installed."
	warn "  1. In a browser, open https://www.nexusmods.com/skyrimspecialedition/mods/32444 (free account needed)"
	warn "  2. Files tab: download 'All in one (Anniversary Edition)'"
	warn "  3. From the archive, copy the versionlib-*.bin files into:"
	warn "     $DATA/SKSE/Plugins/"
fi

echo
if [[ $MISSING -eq 0 ]]; then
	say "All set. Switch to Gaming Mode and press Play on Skyrim."
	echo "    Log: $PFX/drive_c/users/steamuser/Documents/My Games/Skyrim Special Edition/SKSE/SpectralFairy.log"
else
	say "Spectral Fairy is installed. Finish the steps marked ! above, then run this again."
fi
