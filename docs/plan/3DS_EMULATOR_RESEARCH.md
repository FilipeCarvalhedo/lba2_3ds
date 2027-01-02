# Nintendo 3DS emulator research

Status: Research
Tested: 2027-01-01

## Environment

- Host: Windows 11, Intel Core i5-12500H, 40 GB RAM, NVIDIA GeForce RTX 3050
	Laptop GPU.
- Emulator: Azahar 2127.1.1, installed with winget.
- Azahar accepts the project's `.3dsx` homebrew. Its virtual SD is `%APPDATA%/Azahar/sdmc`.
- The app expects game data at `sdmc:/lba2/` and writable logs/saves at `sdmc:/3ds/lba2cc/user/`.
- The test build was installed as `sdmc:/3ds/lba2cc/lba2cc.3dsx`.

## Boot result

The first launch stopped during asset preflight because `video/VIDEO.HQR` was
absent. The file is present in the user's own `TWINSEN.BIN` at
`/TWINSEN/VIDEO/VIDEO.HQR`; `scripts/dev/iso_bin.py` extracted it to the
emulator's virtual SD. The extracted file is 231,403,412 bytes. No repository or
physical SD game files were changed by this extraction.

After extraction, `adeline.log` reported:

```text
Assets: sdmc:/lba2/ (LBA2_GAME_DIR)
Assets 1 missing (0 required)
Ready in 12.81s
```

The one missing asset was the optional music directory. The boot banner shows
the game reached its ready state, but that is not proof of a playable game:
Azahar displayed a black screen at 0 FPS. Sending the mapped A key produced no
visible response. Azahar also logged `ConfigureNew3DSCPU` as unimplemented and
repeated unmapped memory accesses. The `.3dsx` loader's missing title ID message
appeared as well; by itself that message did not prevent the app from reaching
`Ready`.

Conclusion: Azahar's homebrew loader starts this build, but this run did not
validate rendering, controls, a new game, or campaign progress. Do not treat it
as a 3DS gameplay pass. A physical New 3DS or an emulator with compatible New
3DS HLE behavior is still needed for that acceptance check.

## CIA launch data abort

On 2027-01-01, a CIA installed by FBI crashed on the New 3DS before showing the
game screen. Luma's dump `crash_dump_00000021.dmp` reports an ARM11 data abort,
`FAR=0x00000004`, `R0=0`, `PC=0x00162B8C`, and `LR=0x00162B28`. The dump was
listed by the console's FTP server but the connection dropped before it could
be downloaded; the register values above were read from the photographed Luma
screen.

The local ELF for the same source commit disassembles the PC as
`str r6, [r4, r7, lsl #2]` in `Lba2Main`, with `r4=0` and `r7=1` matching the
reported fault address `0x4`. In source, argument filtering writes
`argv[write] = NULL` even when no arguments were supplied. A CIA launched from
HOME Menu can enter with `argc=0` and `argv=NULL`; that makes this terminator
write hit `0x4` before normal startup. `LIB386/PLATFORM/3DS/ENTRY.CPP` now
substitutes a static `argv` containing only `lba2cc` when the launcher supplies
no usable argument vector. Real launcher arguments are left unchanged.

This diagnosis explains the fault shown in the dump, and the entrypoint fix
compiles in the pinned 3DS build. The CIA with this fix still needs to be
reinstalled and tried on hardware. It does not resolve or validate the earlier
Azahar black-screen/New 3DS HLE issue, nor does it establish campaign
playability.

## Bottom-screen translations

The 3DS panel now passes the active `Language` value and a translation callback
through `ThreeDSBottomState`. `SIDEPANEL_3DS.CPP` resolves labels with the
existing `Lang_Label` catalog API; the renderer remains independent of
game-language globals. `SOURCES/MENU_LABELS.TSV` contains six-language rows for
the tabs, map legend, inventory prompt, and item names. The empty-game-state
message `SEM PARTIDA` was removed rather than translated.

The renderer test passed 9/9 cases with 289,145 assertions, including a
pixel-buffer check that changing language changes the map labels, inventory
prompt, and selected item name. The 3DS ARM build compiled, and the resulting
`.3dsx` was uploaded to the main Homebrew path with a matching SHA-256 after FTP
download. The catalog check verifies structural completeness and consistency;
the new wording has not had a native-speaker review.