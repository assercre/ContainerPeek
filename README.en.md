# ContainerPeek 2.0.0 · Bedrock Edition

[简体中文](README.md) · **English** · [Build instructions](BUILD.md)

Aim at a chest to see its slots, item counts and remaining space without opening it. Check villager beds and workstations, inspect hoppers, and track mob conversions. Hold **Left Alt** for details, **F8** to pin, **J** for links, and **K** to toggle previews.

![ContainerPeek](assets/containerpeek.jpg)

## Downloads for Windows x64

Install one client package for single player. In multiplayer, the host needs the server package in the same row for live inventory and villager data. LL means LeviLamina.

| Game build | Client · LL | BDS · LL | Server folder | Source |
|---|---|---|---|---|
| **1.26.60.05** | [.mcmod ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Survival-Client-v2.0.0-MC26.60-Windows-x64.mcmod) · 26.60.14 | [.zip ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Server-v2.0.0-MC26.60-Windows-x64.zip) · 26.60.7 | `mods/ContainerPeek/` | [2.0.0](https://github.com/assercre/ContainerPeek/tree/v2.0.0) |
| **1.26.51.01** | [.mcmod ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Survival-Client-v2.0.0-MC26.51-Windows-x64.mcmod) · 26.51.9 | [.zip ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Server-v2.0.0-MC26.51-Windows-x64.zip) · 26.51.9 | `plugins/ContainerPeek/` | [2.0.0-mc26.51](https://github.com/assercre/ContainerPeek/tree/v2.0.0-mc26.51) |
| **1.26.40.05** | [.mcmod ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Survival-Client-v2.0.0-MC26.40-Windows-x64.mcmod) · 26.40.6 | [.zip ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Server-v2.0.0-MC26.40-Windows-x64.zip) · 26.40.6 | `plugins/ContainerPeek/` | [2.0.0-mc26.40](https://github.com/assercre/ContainerPeek/tree/v2.0.0-mc26.40) |
| **1.26.32.02** | [.mcmod ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Survival-Client-v2.0.0-MC26.32-Windows-x64.mcmod) · 26.32.4 | [.zip ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Server-v2.0.0-MC26.32-Windows-x64.zip) · 26.32.4 | `plugins/ContainerPeek/` | [2.0.0-mc26.32](https://github.com/assercre/ContainerPeek/tree/v2.0.0-mc26.32) |
| **1.26.20.04** | [.mcmod ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Survival-Client-v2.0.0-MC26.20-Windows-x64.mcmod) · 26.20.7 | [.zip ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Server-v2.0.0-MC26.20-Windows-x64.zip) · 26.20.7 | `plugins/ContainerPeek/` | [2.0.0-mc26.20](https://github.com/assercre/ContainerPeek/tree/v2.0.0-mc26.20) |
| **1.26.10.04** | [.mcmod ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Survival-Client-v2.0.0-MC26.10-Windows-x64.mcmod) · 26.10.14 | [.zip ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Server-v2.0.0-MC26.10-Windows-x64.zip) · 26.10.14 | `plugins/ContainerPeek/` | [2.0.0-mc26.10](https://github.com/assercre/ContainerPeek/tree/v2.0.0-mc26.10) |
| **1.21.132.01** | [.mcmod ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Survival-Client-v2.0.0-MC1.21.132-Windows-x64.mcmod) · 1.9.9 | [.zip ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Server-v2.0.0-MC1.21.132-Windows-x64.zip) · 1.9.9 | `plugins/ContainerPeek/` | [2.0.0-mc1.21.132](https://github.com/assercre/ContainerPeek/tree/v2.0.0-mc1.21.132) |
| **1.21.124.02** | [.mcmod ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Survival-Client-v2.0.0-MC1.21.124-Windows-x64.mcmod) · 1.8.0-rc.2 | [.zip ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Server-v2.0.0-MC1.21.124-Windows-x64.zip) · 1.8.0-rc.2 | `plugins/ContainerPeek/` | [2.0.0-mc1.21.124](https://github.com/assercre/ContainerPeek/tree/v2.0.0-mc1.21.124) |

In LeviLauncher, choose your game instance and search for ContainerPeek. Compatibility tags may appear under prereleases. You can also import the matching .mcmod directly. To upgrade a server, stop it, back up the instance and extract the ZIP at the server root. Keep the existing config directory.

> [!IMPORTANT]
> Fresh server installs restrict previews to operators. Setting operatorsOnly to false allows ordinary players with the client mod to inspect other players’ chests. The plugin does not check claims or chest locks. Camera positions are reported by the client. Default reach is 6 blocks for the player and 15 from the camera, with no limit on the distance between the player and the camera.

## Lamium

Choose the green **Container Preview** button at the top, immediately left of Search. The switch under Items controls Lamium's own inventory tooltips. Without Lamium use the lower-right entry in the pause menu.

![Top-center container preview settings button](docs/images/lamium-containerpeek-entry.png)

Enable **Keep health in preview** on page 4 of the advanced tools, under Villages and mobs. Leave Mob health enabled in the object filter. This keeps both health displays visible.

## Compatibility

Bedrock 26.60 supports both transports. Older versions use the script channel. Start the built-in camera in first person on 26.10 and 26.20. Bedrock 1.21.132 may show different growth and hover states. On 1.21.124 use the pause menu and player view. Items use 2D textures or labels. The camera and custom outlines are unavailable, and changing the field of view may shift links.

All packages were compiled and checked. The 26.60 server package was run in an isolated BDS. Older ports underwent simulated protocol and HUD checks. Full in-game coverage is still pending.

![Double chest preview](assets/double-chest-shulker.png)

![Chest minecart preview](assets/chest-minecart-shulker.png)
