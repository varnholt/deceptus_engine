#!/bin/bash
# Installs the latest Linux build of the game on a Steam Deck and adds it to Steam's library.
#
# The bench sends this script over ssh and runs it on the Deck (see steamdeck.cpp), with these
# variables set:
#   PACKAGE_ADDRESS        the Linux zip of the latest release
#   INSTALL_DIRECTORY      the game's folder, relative to the home directory
#   GAME_NAME              the name the game gets in Steam's library
#   CLOSE_RUNNING_GAME     1 to close a game that is running, otherwise the install stops
#   SHORTCUT_PROGRAM       steamshortcut.py, which adds the game to Steam
#
# The Deck downloads the build itself, so nothing but this script goes over ssh. The installed game
# is replaced only once the new one is unpacked and has every library it needs.

set -euo pipefail

install_directory="$HOME/$INSTALL_DIRECTORY"
incoming_directory="$install_directory.incoming"
game_process_pattern="^$install_directory/"

# exit codes the bench explains
exit_code_game_running=3
exit_code_build_too_new=4
exit_code_library_missing=5

echo "connected to $(hostname) as $(whoami)"

if pgrep -f "$game_process_pattern" > /dev/null; then
   if [ "$CLOSE_RUNNING_GAME" != 1 ]; then
      echo "$GAME_NAME is running on the Deck; close it, or let the install close it" >&2
      exit "$exit_code_game_running"
   fi

   echo "closing the running game"
   pkill -f "$game_process_pattern" || true
   for attempt in $(seq 1 10); do
      if ! pgrep -f "$game_process_pattern" > /dev/null; then
         break
      fi
      sleep 1
   done
   pkill -KILL -f "$game_process_pattern" || true
fi

rm -rf "$incoming_directory"
mkdir -p "$incoming_directory/package"

echo "downloading $PACKAGE_ADDRESS"
curl --fail --location --silent --show-error --output "$incoming_directory/package.zip" "$PACKAGE_ADDRESS"

# bsdtar comes with pacman on SteamOS and unpacks zip files; unzip is not installed
bsdtar -xf "$incoming_directory/package.zip" -C "$incoming_directory/package"
rm -f "$incoming_directory/package.zip"
cd "$incoming_directory/package"
if [ -f build.txt ]; then
   cat build.txt
fi

# the build must not need a newer c or c++ library than SteamOS has
newest_symbol_version() {
   LC_ALL=C grep -aoE "$1[0-9.]*[0-9]" "$2" | sort -uV | tail -1 || true
}

for library in "GLIBC_2\. /usr/lib/libc.so.6" "GLIBCXX_3\.4\. /usr/lib/libstdc++.so.6"; do
   read -r symbol_prefix library_file <<< "$library"
   needed_version=$(newest_symbol_version "$symbol_prefix" deceptus)
   available_version=$(newest_symbol_version "$symbol_prefix" "$library_file")
   if [ -n "$needed_version" ] && [ "$(printf '%s\n%s\n' "$needed_version" "$available_version" | sort -V | tail -1)" != "$available_version" ]; then
      echo "the build needs $needed_version, but the Deck only has $available_version; the installed game stays" >&2
      rm -rf "$incoming_directory"
      exit "$exit_code_build_too_new"
   fi
done

chmod +x deceptus run.sh

# run.sh links the libraries' short names at its first start; ldd needs them now
for library_file in lib/*.so.*; do
   if [ ! -e "$library_file" ]; then
      continue
   fi
   file_name="${library_file##*/}"
   short_name=$(echo "$file_name" | grep -oE '.*\.so\.[0-9]+' || true)
   if [ -n "$short_name" ] && [ ! -e "lib/$short_name" ]; then
      ln -s "$file_name" "lib/$short_name"
   fi
done

missing_libraries=$(LD_LIBRARY_PATH="$PWD/lib" ldd ./deceptus | grep 'not found' || true)
if [ -n "$missing_libraries" ]; then
   echo "$missing_libraries" >&2
   echo "the build would not start on the Deck; the installed game stays" >&2
   rm -rf "$incoming_directory"
   exit "$exit_code_library_missing"
fi

cd "$HOME"
rm -rf "$install_directory"
mv "$incoming_directory/package" "$install_directory"
rm -rf "$incoming_directory"
echo "installed in $install_directory"

python3 - "$install_directory" "$GAME_NAME" <<< "$SHORTCUT_PROGRAM"
