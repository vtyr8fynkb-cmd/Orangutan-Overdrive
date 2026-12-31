# Orangutan Overdrive

A small 2D SDL2 arcade car-soccer game built for the TrimUI Brick running NextUI. The game renders at 512×384 and scales to the Brick's 1024×768 screen with nearest-neighbor pixels. It draws its jungle arena, pixel cars, orangutan celebrations, UI, and an original chiptune directly in code, so there are no external art or audio assets to install.

## Play

- **Quick Play** starts a match against a simple CPU driver.
- **Garage** selects 18 real-world make/model text entries, 12 paint colors, and one of four orangutan goal celebrations. The silhouette set and paint choice persist between launches.
- **LAN Match** hosts or joins a same-Wi-Fi match over UDP port `42816`. The host screen shows its IPv4 address. On the other Brick, select the host IP row, press A to edit, use left/right to pick an octet and up/down to change it, then press A again and choose Join. Both players need to launch Orangutan Overdrive; this is the game's own LAN connection and does not use NextUI's emulator netplay service.
- **Options** sets the match clock, music, and one of three gravity fields: Jungle, Moon, or Heavy.

Goals play a short replay, then reset to kickoff. First to five wins; if time expires tied, the next goal wins.

### Controls

| Brick control | Menus | Match |
| --- | --- | --- |
| D-pad | Move selection / edit LAN address | Drive left and right |
| A | Select | Jump |
| B | Back | Leave the match |
| Y | — | Boost |
| X / R1 | — | Tilt right in the air |
| L1 | — | Tilt left in the air |
| START | — | Pause / resume |
| MENU + SELECT | Exit to NextUI | Exit to NextUI |

Keyboard controls for a desktop SDL build are arrows, Enter, Backspace, Space, Left Shift, Q/E, and Escape.

## Build a NextUI package

Docker is used to cross-compile the game as an ARM64 Linux binary with SDL2. On Windows, open PowerShell in this folder and run:

```powershell
./build.ps1
```

On Linux, macOS, or WSL with Docker:

```sh
chmod +x build.sh
./build.sh
```

The package is written to `dist/OrangutanOverdrive-NextUI.zip`. Unzip it at the root of the NextUI SD card, then launch **OrangutanOverdrive** under **Tools**. The included pak folder is `Tools/tg5040/OrangutanOverdrive.pak/`.

### Build on GitHub instead

This project includes `.github/workflows/build-nextui.yml`. Create a GitHub repository for this project, upload/push the project files to its `main` branch, then open the repository's **Actions** tab. The workflow builds the ARM64 `.pak` and attaches `OrangutanOverdrive-NextUI.zip` as a downloadable artifact. Download that artifact from the completed workflow run and unzip it at the root of the NextUI SD card. GitHub Actions artifacts are files produced by a workflow run and can be downloaded afterward ([GitHub Actions artifact docs](https://docs.github.com/en/actions/tutorials/store-and-share-data)).

No compiled Brick binary has been produced in this workspace. Use the GitHub Actions workflow above, or run the local build script on a system with Docker, to create the device binary and install ZIP.

## Notes

The car roster uses make/model names as text labels. All car art is original generic arcade pixel art; there are no manufacturer logos or copied game assets. Netplay is direct IPv4 UDP on a local network, without matchmaking or internet relay. The Brick package and multiplayer behavior still need a real-device run to confirm the SDL framebuffer/audio setup and Wi-Fi behavior on the user's NextUI card.
