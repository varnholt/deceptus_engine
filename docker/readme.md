# Docker

The bench (`tools/bench`) builds the Linux and Switch games in containers, so Windows needs neither
a Linux toolchain nor devkitPro:

|File|What uses it|
|-|-|
|`Dockerfile.dev`|The bench's Linux build on Windows builds it as the image `deceptus-engine-dev`: Arch Linux with the game's libraries|
|`build.sh`|Runs in that image and builds the game into `build_linux`|
|`build_switch.sh`|Runs in `devkitpro/devkita64` and builds the Switch game or a diagnostic project; the bench, the Switch CI workflow and [doc/switch_build.md](../doc/switch_build.md) call it|

For a shell in the Linux image, after one bench build, from the repository root:

```bash
docker run -it --rm -v "${PWD}:/workspace" -w /workspace deceptus-engine-dev bash
```

A Steam Deck gets the game from the bench's **Release** page, which installs the latest Linux
build of the release on it and adds it to Steam (see `tools/bench/README.md`).
