# ContainerPeek 2.0.0 · Bedrock Edition

[简体中文](README.md) · **English** · [Build instructions](BUILD.md)

> [!WARNING]
> **We recommend Bedrock 1.26.60. It is the only version with extensive in-game testing.**
>
> The other seven client and server builds have had limited testing. **1.21.124 carries the greatest compatibility risk** because it requires a release candidate of LeviLamina and has fewer rendering features. Back up your world and settings first. Try older builds on a test server before deploying them.
>
> Please [report problems](https://github.com/assercre/ContainerPeek/issues/new?template=bug_report.yml) with **an in-game screenshot** whenever possible.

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

## Compatibility and test coverage

All 16 packages passed build and file checks. Only 1.26.60 received extensive in-game testing. Its release server package also started, ran and shut down in an isolated Bedrock Dedicated Server. The other seven versions had client replay and server protocol simulations, with detailed in-game and multiplayer testing still pending.

| Bedrock version | Known differences | What to check first |
| --- | --- | --- |
| **1.26.60** (recommended) | Binary and script messaging | Switching double chests, breaking one as its preview appears, thin links in crowded villages and long sessions in settings |
| **1.26.51, 1.26.40, 1.26.32** | Script messaging | Inventory refreshes after switching chests and correct bed and workstation links |
| **1.26.20, 1.26.10** | Start the built-in camera in first person | Target and link alignment after switching camera modes |
| **1.21.132** | Limited information on growth pauses and hover state | Growth indicators and duplicate hover tooltips |
| **1.21.124** (highest compatibility risk) | Requires LeviLamina 1.8.0-rc.2. Use the pause menu and player view. Free camera and custom outlines are unavailable. Items use 2D textures or labels with counts. | Check loading and item icons. Changing the field of view may shift villager links. |

These checks reflect likely trouble spots. We have no failure-rate data. All older versions use script messaging and need a matching server package for live inventories and villager ownership. The mod does not enable cross-version multiplayer.

## Reporting a problem

Please [open an issue](https://github.com/assercre/ContainerPeek/issues/new?template=bug_report.yml) with **an in-game screenshot** when possible. Keep the crosshair, target and preview visible, or include the affected setting. Hide server addresses and private chat. If the game crashes before you can take a screenshot, you can still submit a report.

Include your game, mod and LeviLamina versions, single-player or multiplayer mode, Lamium status and steps to reproduce.

![Double chest preview](assets/double-chest-shulker.png)

![Chest minecart preview](assets/chest-minecart-shulker.png)
