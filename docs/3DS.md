# Nintendo 3DS homebrew

**Status: Experimental.** The rolling `latest` release carries an FBI-installable CIA for New Nintendo 3DS. It is still version `0.14.0-dev`, not `1.0.0`: the project release bar requires full feature parity, community playtests and CI on Linux, macOS and Windows. The Azahar test reached the game's `Ready` message but rendered a black screen at 0 FPS, so emulator gameplay is not accepted. See [the emulator findings](plan/3DS_EMULATOR_RESEARCH.md).

## Install with FBI

The console needs custom firmware and FBI installed. To use the QR, open FBI and choose **Remote Install → Scan QR Code**, then scan it from another display:

![FBI installation QR for the latest 3DS CIA](images/3ds-fbi-install.svg)

To install using only the 3DS, choose **Remote Install → Enter URL** in FBI and type the direct CIA URL below. FBI downloads and installs the CIA from the rolling release. The package is homebrew built with makerom's test keychain; it requires custom firmware and is not suitable for a stock, unmodified console.

Direct CIA URL, for FBI's URL install option:

```text
https://github.com/FilipeCarvalhedo/lba2_3ds/releases/download/latest/lba2cc-3ds.cia
```

The CIA uses a fixed Title ID so a later rolling build replaces the same HOME Menu title. A local package uses the root `VERSION` value (`0.14.0-dev` becomes title version 1400); a rolling build adds its GitHub Actions run number so FBI sees each update as newer. Saves and settings remain in `sdmc:/3ds/lba2cc/user/` when updating.

## Supply game data

Retail game data is not included in the CIA. Copy the files from a legally owned classic LBA2 installation to `sdmc:/lba2/`; at minimum the root must contain `LBA2.HQR`. Keep the original `VIDEO/`, `VOX/` and `MUSIC/` directories when present. For sound effects, dump the DSP firmware from your own console to `sdmc:/3ds/dspfirm.cdc`; it is not included. See [game data](GAME_DATA.md) for accepted layouts and the disc-image option.

## Build and package

With Bash and Docker Engine or Docker Desktop available:

```bash
bash scripts/dev/build-3ds.sh
```

On Rancher Desktop, run this from a shell that has both Bash and Docker
integration enabled. The wrapper uses the digest-pinned devkitARM image in
`docker/3ds-image.txt`. Inside its disposable container, it downloads makerom
v0.18.3 from the upstream release and verifies its SHA-256 from
`scripts/dev/build-3ds-container.sh`. Outputs:

- `out/lba2cc-3ds.cia` for FBI installation and QR distribution.
- `out/build/3ds-sfx/SOURCES/lba2cc.3dsx` for Homebrew Launcher.

The CIA Title ID is fixed so later versions install as updates. Its title
version is derived from the root `VERSION` (`0.14.0-dev` packages as 1400).
Makerom's test target requires custom firmware; this package is not for stock
consoles.

The CIA contains only the executable and generated app metadata. Never add retail HQRs, disc images, voices, music, firmware or saves to this repository or release package.

## Test status

The renderer's host test passes, and the 3DS ARM build and CIA packaging complete. This proves compilation and package generation, not gameplay. The New 3DS has not completed a full-playthrough acceptance test; do not describe the rolling package as stable or `1.0.0` yet.
