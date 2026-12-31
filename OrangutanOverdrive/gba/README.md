# GBA build of Orangutan Overdrive

This is a GBA-native version for NextUI's Game Boy Advance emulator. It keeps the jungle car-soccer theme, gravity and boost, score, replay, garage paint/celebrations, and synthesized chiptune. It uses the GBA's 240×160 display and buttons.

## Build

Install devkitPro with the **GBA Development** component, then open its terminal in this folder and run:

```sh
make
```

The output will be `OrangutanOverdrive.gba`. Copy that ROM to the SD card's GBA ROM folder (usually `Roms/Game Boy Advance (GBA)`) and launch it in NextUI.

## Controls

- D-pad: navigate / drive
- A: select / jump
- B: back / boost
- L/R: not currently used
- Start: pause during a match

This ROM currently has single-player Quick Play against a CPU. It does not yet implement the GBA serial or wireless-adapter protocol, so it will not participate in NextUI GBA link netplay. The GBA emulator can provide multiplayer to games that implement one of those link modes; that support is separate from putting a ROM in the GBA folder.

The build toolchain is not installed in the current workspace, so this source has not been compiled into a `.gba` file here.
