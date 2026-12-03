"""Adds an installed game to Steam's library as a non-Steam game, with its artwork.

Usage: python3 steamshortcut.py <install directory> <game name>

steamdeckinstall.sh runs it on the Deck after installing. Steam keeps non-Steam games in
userdata/<account>/config/shortcuts.vdf, a binary key-value file, and their artwork in
config/grid, named after the shortcut's id. The game's artwork comes with the build, in the
`steam` folder next to run.sh.

Steam writes shortcuts.vdf from memory when it exits, which would drop an entry added while it
runs, so Steam is closed before the file changes and started again afterwards. That happens only
when the entry is new or changed; later installs only refresh the artwork.
"""

import os
import shutil
import struct
import subprocess
import sys
import time
import zlib

STEAM_DIRECTORY = os.path.expanduser("~/.local/share/Steam")

# the field types of steam's binary key-value files that shortcuts.vdf uses
MAP_FIELD = 0
TEXT_FIELD = 1
NUMBER_FIELD = 2
END_OF_MAP = 8

# the artwork steam shows, by the suffix it expects after the shortcut id
ARTWORK_FILES = {
    "p.png": "capsule.png",  # the library's portrait cover
    ".png": "wide.png",  # the wide cover of recently played games
    "_hero.png": "hero.png",  # the banner above the game's page
    "_logo.png": "logo.png",  # drawn over the banner
}
ICON_FILE = "icon.png"

# how long steam may take to close, and to come back after a restart
STEAM_CLOSE_TIMEOUT_SECONDS = 30
STEAM_RESTART_TIMEOUT_SECONDS = 20


def read_map(data, position):
    entries = {}
    while True:
        field_type = data[position]
        position += 1
        if field_type == END_OF_MAP:
            return entries, position

        key_end = data.index(b"\0", position)
        key = data[position:key_end].decode("utf-8", "surrogateescape")
        position = key_end + 1

        if field_type == MAP_FIELD:
            value, position = read_map(data, position)
        elif field_type == TEXT_FIELD:
            value_end = data.index(b"\0", position)
            value = data[position:value_end].decode("utf-8", "surrogateescape")
            position = value_end + 1
        elif field_type == NUMBER_FIELD:
            (value,) = struct.unpack_from("<i", data, position)
            position += 4
        else:
            raise ValueError(f"unknown field type {field_type} in shortcuts.vdf")

        entries[key] = value


def write_map(entries):
    data = bytearray()
    for key, value in entries.items():
        encoded_key = key.encode("utf-8", "surrogateescape") + b"\0"
        if isinstance(value, dict):
            data += bytes([MAP_FIELD]) + encoded_key + write_map(value)
        elif isinstance(value, int):
            data += bytes([NUMBER_FIELD]) + encoded_key + struct.pack("<i", value)
        else:
            data += bytes([TEXT_FIELD]) + encoded_key + value.encode("utf-8", "surrogateescape") + b"\0"
    data += bytes([END_OF_MAP])
    return bytes(data)


def read_shortcuts(shortcuts_file):
    if not os.path.exists(shortcuts_file):
        return {"shortcuts": {}}

    with open(shortcuts_file, "rb") as file:
        data = file.read()

    shortcuts, _ = read_map(data, 0)
    shortcuts.setdefault("shortcuts", {})
    return shortcuts


def shortcut_id(launcher, game_name):
    """the id steam gives a non-steam game: a checksum of what it starts and its name, with the top bit set"""
    return zlib.crc32((launcher + game_name).encode("utf-8")) | 0x80000000


def as_signed(number):
    return number - (1 << 32) if number >= (1 << 31) else number


def as_unsigned(number):
    return number + (1 << 32) if number < 0 else number


def find_entry(entries, game_name, launcher):
    for entry in entries.values():
        if (entry.get("AppName") == game_name) or (entry.get("Exe") == launcher):
            return entry
    return None


def updated_entry(entry, game_name, launcher, install_directory, icon):
    """the entry with what the install decides, everything the player set in steam kept"""
    updated = dict(entry) if entry is not None else {
        "appid": as_signed(shortcut_id(launcher, game_name)),
        "ShortcutPath": "",
        "LaunchOptions": "",
        "IsHidden": 0,
        "AllowDesktopConfig": 1,
        "AllowOverlay": 1,
        "OpenVR": 0,
        "Devkit": 0,
        "DevkitGameID": "",
        "DevkitOverrideAppID": 0,
        "LastPlayTime": 0,
        "FlatpakAppID": "",
        "tags": {},
    }
    updated.setdefault("appid", as_signed(shortcut_id(launcher, game_name)))
    updated["AppName"] = game_name
    updated["Exe"] = launcher
    updated["StartDir"] = f'"{install_directory}"'
    updated["icon"] = icon
    return updated


def steam_accounts():
    userdata_directory = os.path.join(STEAM_DIRECTORY, "userdata")
    if not os.path.isdir(userdata_directory):
        return []

    # the folder "0" is no account; it holds what steam stores before anyone has logged in
    return [
        os.path.join(userdata_directory, name, "config")
        for name in sorted(os.listdir(userdata_directory))
        if name.isdigit() and (name != "0") and os.path.isdir(os.path.join(userdata_directory, name, "config"))
    ]


def is_running(process_name):
    return subprocess.run(["pgrep", "-x", process_name], stdout=subprocess.DEVNULL).returncode == 0


def wait_until(condition, timeout_seconds):
    for _ in range(timeout_seconds):
        if condition():
            return True
        time.sleep(1)
    return condition()


def close_steam():
    print("closing Steam to add the game to its library")
    subprocess.run(["steam", "-shutdown"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    if not wait_until(lambda: not is_running("steam"), STEAM_CLOSE_TIMEOUT_SECONDS):
        raise RuntimeError("Steam did not close; the game was installed, but is not in Steam's library yet")


def start_steam():
    # game mode starts steam again by itself; the desktop needs it started
    if wait_until(lambda: is_running("steam"), STEAM_RESTART_TIMEOUT_SECONDS):
        print("Steam is running again")
        return

    if is_running("plasmashell"):
        environment = dict(os.environ, DISPLAY=":0", XDG_RUNTIME_DIR=f"/run/user/{os.getuid()}")
        subprocess.Popen(
            ["steam", "-silent"],
            env=environment,
            stdin=subprocess.DEVNULL,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
            start_new_session=True,
        )
        print("started Steam again on the desktop")
        return

    print("start Steam again to see the game in the library")


def copy_artwork(artwork_directory, grid_directory, shortcut):
    os.makedirs(grid_directory, exist_ok=True)
    for suffix, artwork_file in ARTWORK_FILES.items():
        source = os.path.join(artwork_directory, artwork_file)
        if os.path.exists(source):
            shutil.copyfile(source, os.path.join(grid_directory, f"{shortcut}{suffix}"))


def main():
    install_directory, game_name = sys.argv[1], sys.argv[2]
    # steam keeps the program and its folder quoted
    launcher = f'"{os.path.join(install_directory, "run.sh")}"'
    artwork_directory = os.path.join(install_directory, "steam")
    icon = os.path.join(artwork_directory, ICON_FILE)

    accounts = steam_accounts()
    if not accounts:
        print("no Steam account on the Deck has logged in yet; add the game to Steam by hand")
        return

    changed_files = {}
    for account in accounts:
        shortcuts_file = os.path.join(account, "shortcuts.vdf")
        shortcuts = read_shortcuts(shortcuts_file)
        entries = shortcuts["shortcuts"]

        entry = find_entry(entries, game_name, launcher)
        new_entry = updated_entry(entry, game_name, launcher, install_directory, icon)
        if new_entry != entry:
            if entry is None:
                next_index = max((int(key) for key in entries if key.isdigit()), default=-1) + 1
                entries[str(next_index)] = new_entry
            else:
                entry.clear()
                entry.update(new_entry)
            changed_files[shortcuts_file] = write_map(shortcuts)

        copy_artwork(artwork_directory, os.path.join(account, "grid"), as_unsigned(new_entry["appid"]))

    if not changed_files:
        print(f"{game_name} is in Steam's library; its artwork is refreshed")
        return

    was_steam_running = is_running("steam")
    if was_steam_running:
        close_steam()

    for shortcuts_file, data in changed_files.items():
        with open(shortcuts_file, "wb") as file:
            file.write(data)
    print(f"added {game_name} to Steam's library")

    if was_steam_running:
        start_steam()


if __name__ == "__main__":
    main()
