<img align="right" src="assets/containerpeek-icon.png" width="96" height="96" alt="A crosshair on a chest with a diamond, a gold ingot and an apple in the preview below">

# ContainerPeek for Bedrock

**[Try the 3.0.0 beta](https://github.com/assercre/ContainerPeek/releases/tag/v3.0.0-beta.1)** for Bedrock 1.26.60. It adds area surveys, mob counters, structure spawn markers and a shared HUD layout editor. [Beta source](https://github.com/assercre/ContainerPeek/tree/beta/3.0.0) · [Changes and shortcuts in Chinese](CHANGELOG-3.0.0.md). The guide below covers stable 2.1.

**Aim at a chest to see its contents without opening it.** Hold **Left Alt** and hover over a shulker box to look inside. Press **F8** to keep the preview on screen while you turn away.

[Download 2.1](https://github.com/assercre/ContainerPeek/releases/tag/v2.1.0) · [Other versions](#downloads-for-windows-x64) · [Report a problem](https://github.com/assercre/ContainerPeek/issues/new?template=bug_report.yml) · [简体中文](README.md)

![A double chest and its inventory under the crosshair](assets/containerpeek.jpg)

## What can I check?

| Question | Aim at | What to look for |
| --- | --- | --- |
| Will the next stack fit? | A chest, barrel or minecart | Hold **Left Alt** over an item for its total and remaining space. Switch between the original grid, occupied slots and item totals. |
| Who owns this bed? | A bed or workstation | Follow the link to its owner. Aim at a villager to check their profession, bed and workstation. **J** toggles villager links. |
| Why has my sorter stopped? | A hopper | Press **Left Alt + R** to trace up to 31 hoppers. Check the outlet, redstone lock, available space and loops. |
| Where does the signal change? | Redstone dust, a repeater or a comparator | Check signal strength, repeater delay and locking, or compare rear and side inputs with the output. |
| Why is my crop stuck? | Crops, stems or farmland | Check growth stage, light, moisture and space for fruit. Aim at a beehive for honey and harvesting tips. |
| When can I breed these animals? | An animal | Check growth, food and cooldowns. Mobs undergoing conversion can also show a timer. |
| Can I inspect a machine from above? | Machinery in loaded chunks | Select the built-in camera and press **F4**. Your character stays behind and can still take damage. |

These are the default 2.1 shortcuts. Some features need to be enabled under Advanced. Live inventories, villager ownership and detailed timers require a matching server package in multiplayer.

## Look inside a shulker box

Aim at either half of a double chest for all 54 slots. Hold **Left Alt** and move the pointer into the nested grid to inspect items without moving them.

![A double chest with a nested shulker box preview](assets/double-chest-shulker.png)

<details>
<summary>See the same preview in a chest minecart</summary>

![The second shulker box in a chest minecart](assets/chest-minecart-shulker.png)

</details>

## Set up your HUD

Open **ContainerPeek** at the bottom right of the pause menu. With Lamium enabled, use the green button at the top center, just left of search. The similarly named item tooltip switch belongs to Lamium.

<details>
<summary>Find ContainerPeek in Lamium</summary>

![ContainerPeek at the top of Lamium settings](docs/images/lamium-containerpeek-entry.png)

</details>

- **Health bars** are off by default in 2.1. Open Advanced, then Display & keys. Choose overhead priority, overhead only or both locations. Adjust range, size, count and overlap prevention.
- **Position and colors.** Drag the panel in the layout editor and scroll to resize. Use the color swatch beside a target to change its background.
- **Links.** Adjust four line widths, colors and motion. Creaking links to their hearts have a separate switch.
- **Extensions.** Search 53 options with **Ctrl + F**. Hover over an option for help.
- **Presets.** Click an empty card to save or a filled card to load a draft. Double-click to confirm replacement. Rename any of the four cards or import and export JSON files.

Save on the main screen. Press **K** to toggle previews in game. Hold **Left Alt** and press **PgUp / PgDn** for longer panels.

## Downloads for Windows x64

Single player needs only the client. In multiplayer install the server ZIP from the same row. LL means LeviLamina. Use [LeviLauncher](https://levimc.org/mods/github.com/assercre/ContainerPeek/) or import the matching `.mcmod` file.

> [!IMPORTANT]
> Stop the server and back it up before extracting the ZIP to its root. Keep your existing configuration. Fresh installs allow only operators to preview. The mod does not check claims or chest locks. Disabling `operatorsOnly` lets ordinary players inspect other players' chests. Default reach is 6 blocks from the player or 15 from the camera. Clients report camera position, with no limit on distance from the player.

| Bedrock | Download | Client and LL | Server and LL | Server folder | Checksum |
| --- | --- | --- | --- | --- | --- |
| **1.26.60.05** | [2.1](https://github.com/assercre/ContainerPeek/releases/tag/v2.1.0) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.1.0/ContainerPeek-Survival-Client-v2.1.0-MC26.60-Windows-x64.mcmod) · 26.60.14 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.1.0/ContainerPeek-Server-v2.1.0-MC26.60-Windows-x64.zip) · 26.60.7 | mods | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.1.0/SHA256SUMS.txt) |
| **1.26.51.01** | [2.0.7](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.7) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.7/ContainerPeek-Survival-Client-v2.0.7-MC26.51-Windows-x64.mcmod) · 26.51.9 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.7/ContainerPeek-Server-v2.0.7-MC26.51-Windows-x64.zip) · 26.51.9 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.7/SHA256SUMS.txt) |
| **1.26.40.05** | [2.0.6](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.6) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.6/ContainerPeek-Survival-Client-v2.0.6-MC26.40-Windows-x64.mcmod) · 26.40.6 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.6/ContainerPeek-Server-v2.0.6-MC26.40-Windows-x64.zip) · 26.40.6 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.6/SHA256SUMS.txt) |
| **1.26.32.02** | [2.0.5](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.5) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.5/ContainerPeek-Survival-Client-v2.0.5-MC26.32-Windows-x64.mcmod) · 26.32.4 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.5/ContainerPeek-Server-v2.0.5-MC26.32-Windows-x64.zip) · 26.32.4 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.5/SHA256SUMS.txt) |
| **1.26.20.04** | [2.0.4](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.4) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.4/ContainerPeek-Survival-Client-v2.0.4-MC26.20-Windows-x64.mcmod) · 26.20.7 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.4/ContainerPeek-Server-v2.0.4-MC26.20-Windows-x64.zip) · 26.20.7 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.4/SHA256SUMS.txt) |
| **1.26.10.04** | [2.0.3](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.3) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.3/ContainerPeek-Survival-Client-v2.0.3-MC26.10-Windows-x64.mcmod) · 26.10.14 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.3/ContainerPeek-Server-v2.0.3-MC26.10-Windows-x64.zip) · 26.10.14 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.3/SHA256SUMS.txt) |
| **1.21.132.01** | [2.0.2](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.2) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.2/ContainerPeek-Survival-Client-v2.0.2-MC1.21.132-Windows-x64.mcmod) · 1.9.9 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.2/ContainerPeek-Server-v2.0.2-MC1.21.132-Windows-x64.zip) · 1.9.9 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.2/SHA256SUMS.txt) |
| **1.21.124.02** | [2.0.1](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.1) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.1/ContainerPeek-Survival-Client-v2.0.1-MC1.21.124-Windows-x64.mcmod) · 1.8.0-rc.2 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.1/ContainerPeek-Server-v2.0.1-MC1.21.124-Windows-x64.zip) · 1.8.0-rc.2 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.1/SHA256SUMS.txt) |

**2.1 targets 1.26.60, the only Bedrock version with extensive in-game testing.** The seven older builds use the matching 2.0 packages above. Back up your world and try them on a test server first.

<details>
<summary>Compatibility details for older versions</summary>

| Bedrock version | Known differences | What to check first |
| --- | --- | --- |
| **1.26.60** (recommended) | Binary and script messaging | Switching double chests, breaking one as its preview appears, thin links in crowded villages and long sessions in settings |
| **1.26.51, 1.26.40, 1.26.32** | Script messaging | Inventory refreshes after switching chests and correct bed and workstation links |
| **1.26.20, 1.26.10** | Start the built-in camera in first person | Target and link alignment after switching camera modes |
| **1.21.132** | Limited information on growth pauses and hover state | Growth indicators and duplicate hover tooltips |
| **1.21.124** (highest compatibility risk) | Requires LeviLamina 1.8.0-rc.2. Use the pause menu and player view. Free camera and custom outlines are unavailable. Items use 2D textures or labels with counts. | Check loading and item icons. Changing the field of view may shift villager links. |

</details>

## Reporting a problem

[Report a problem](https://github.com/assercre/ContainerPeek/issues/new?template=bug_report.yml) with **an in-game screenshot** showing your crosshair, target and preview if possible. Hide chat and server addresses. Include the game, mod and loader versions, whether you use Lamium, single player or multiplayer, and steps to reproduce. For a crash, a log also helps.

[Build instructions](BUILD.md) · [All downloads](https://github.com/assercre/ContainerPeek/releases)
