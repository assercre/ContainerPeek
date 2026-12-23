> This mod was made entirely with AI. I just supplied the ideas. I don’t know how to code any of this.

# ContainerPeek 1.1.1

[简体中文](README.md) · **English** · [In-game screenshots](#in-game-screenshots) · [Release notes](CHANGELOG.md)

Aim at a chest to see what's inside. Hold **Left Alt** to move the pointer over a slot and inspect an item. Release the key to look around again. Looking away dismisses the preview. The preview never opens the container or moves items.

![ContainerPeek illustration of a crosshair on a closed chest with a preview of its contents above it](assets/containerpeek.jpg)

## Downloads · ContainerPeek 1.1.1

Choose the package for your game version. For multiplayer, use matching Bedrock builds on both sides.

### Bedrock 26.60 · Recommended downloads

| Package | Install on | Windows x64 requirements |
| --- | --- | --- |
| **[Survival Client 1.1.1 ↓](https://github.com/assercre/ContainerPeek/releases/download/v1.1.1/ContainerPeek-Survival-Client-v1.1.1-MC26.60-Windows-x64.mcmod)** | Each player's PC, including single-player | Bedrock 26.60 · LeviLamina 26.60.14 |
| **[Server 1.1.1 ↓](https://github.com/assercre/ContainerPeek/releases/download/v1.1.1/ContainerPeek-Server-v1.1.1-MC26.60-Windows-x64.zip)** | The server host | BDS 26.60 · LeviLamina 26.60.7 |

**Playing solo?** Install the Survival Client. On a multiplayer server, the host installs Server and each player who wants previews installs the Survival Client. The client works in Creative mode too.

### Compatibility builds for 26.51

Use these packages only with **Bedrock 26.51** and **LeviLamina 26.51.9**. Both packages are **ContainerPeek 1.1.1**. [26.51 guide and source](https://github.com/assercre/ContainerPeek/tree/compat/26.51#english)

| Windows x64 package | Test status |
| --- | --- |
| [26.51 Survival Client ↓](https://github.com/assercre/ContainerPeek/releases/download/v1.1.1/ContainerPeek-Survival-Client-v1.1.1-MC26.51-Windows-x64.mcmod) | **Client tested**. UI and preview simulations passed. |
| [26.51 Server ↓](https://github.com/assercre/ContainerPeek/releases/download/v1.1.1/ContainerPeek-Server-v1.1.1-MC26.51-Windows-x64.zip) | **Server untested**. Build and package checks only. |

## In-game screenshots

**Double chest** — Aim at either half to see all 54 slots in one 9×6 grid. Hold **Left Alt** and hover over a shulker box to see what's inside.

![All 54 double chest slots with the contents of the selected shulker box on the right](assets/double-chest-shulker.png)

**Minecart with chest** — Aim at the minecart to preview its cargo. Here the pointer is over the second shulker box, and its contents appear on the right.

![A chest minecart's 27 slots and the contents of the second shulker box](assets/chest-minecart-shulker.png)

## Changes in 1.1.1

Turning previews off with **K** or in settings stops texture preloading and retries. The client also skips local container sampling and decoding incoming previews. Preloading resumes when previews are enabled and the in-game crosshair is visible. A stationary camera uses fewer hit tests and sends fewer position updates.

### `Lamium` Free Camera

Turn on **Free Camera** in `Lamium` and aim the center crosshair at a chest. A white outline marks the targeted block. Aim at empty space to hide both the outline and the preview. Turn Free Camera off to return to your character’s crosshair.

- **Range** — Free Camera checks the first target within **15 blocks** by default. Your character’s crosshair still reaches **six blocks**. Blocks between the camera and the target obstruct the preview. The camera can travel any distance from the player. Only loaded areas in the current dimension are available.
- **Multiplayer** — Update both packages to 1.1.1 for 15-block Free Camera previews on servers. The client draws the crosshair and outline. Standard previews work without `Lamium`.

## Installation

### Survival client

1. In [LeviLauncher](https://github.com/LiteLDev/LeviLauncher), select the Bedrock instance and check the LeviLamina version against the table. Close Minecraft.
2. Open **Manage Mods** for that instance, choose **Import Resources** and select the downloaded `.mcmod` file. Enable ContainerPeek.
3. Start a world or join a compatible server. Stand a few blocks away from a chest with items and point the crosshair at it.

### Dedicated server

The plugin folder is `mods/ContainerPeek/` on **26.60** and `plugins/ContainerPeek/` on **26.51**.

1. Enter `stop` in the console. Wait for shutdown and back up the server directory. When updating, keep a copy of `config/config.json` from the plugin folder.
2. Extract the Server ZIP into the server root. Check that the plugin folder contains `ContainerPeek.dll` and `manifest.json`. Restore the saved configuration if upgrading.
3. Review the permission settings below, start the server and test with a player who has the client installed.

On **26.60 only**, you can also use [lip](https://levimc.org/lip/) in a server directory with the matching LeviLamina version. Choose one installation method.

```powershell
lip install github.com/assercre/ContainerPeek@1.1.1
```

## Controls and layout

| Action | Result |
| --- | --- |
| Aim at a container | See its icon, name, item counts and durability bars. Both halves of a double chest share one continuous 9×6 grid, including at the seam. |
| Hold Left Alt and hover | Inspect names, durability, enchantments and lore. Hover over a shulker box or bundle to see one level inside. |
| Press K | Toggle previews. Rebind under 开关键. Ctrl, Shift and Alt combinations are supported. |
| Open your inventory or a chest | Hover over a shulker box to see its grid without Left Alt. Normal pickup animations remain enabled. |

### Move and resize the preview

- **Standalone** — Press Esc and choose 容器预览 (Container Preview) at the bottom right. Select 调整布局 (Edit Layout). Use the arrows to switch examples, drag to move the panel and scroll to resize it. Releasing the mouse saves the position. Choose 保存并完成 (Save and Finish) to return to the pause menu.
- **With `Lamium`** — Press L and select 容器预览 to the left of the search box. Move and resize the panel in HUD 布局 (HUD Layout). The standalone button stays hidden while the integration is active. Integration with `Lamium` 0.11.0 was tested on 26.60. The integration remains unverified on 26.51.
- **Fine adjustments** — Drag a number horizontally or use the scroll wheel. Hold Shift for larger steps. You can also click a number and type a value. Press Enter to confirm or Esc to cancel.

`Lamium` is optional. When both mods are active, ContainerPeek checks for conflicting shortcuts, and `Lamium` handles shulker box and bundle previews in the inventory. ContainerPeek saves its settings separately.

## What you can inspect

- **Storage and transport** — Chests, trapped chests, barrels, shulker boxes, hoppers, dispensers and droppers. Ender chests only show the viewer's items.
- **Processing and displays** — Furnaces, blast furnaces and smokers show input, fuel, flame, progress and output. Also supports normal and glow item frames, shelves, chiseled bookshelves, jukeboxes, lecterns, campfires and decorated pots.
- **Entities** — Chest and hopper minecarts, chest boats and rafts, chested donkeys and llamas, and armor stands. Other players' inventories are excluded.
- **Nested items** — Shulker boxes keep all 27 slots. Bundles can show up to 64 stacks. Only data available from the game or server can be displayed. Previewing a loot container never generates its loot.

## Server permissions and compatibility

**Server previews are restricted to operators by default.** Edit `config/config.json` in the server plugin folder. With `"operatorsOnly": false`, players with the client can see inside other players' chests.

**Before upgrading**, review `operatorsOnly` in any existing configuration. The server uses the client’s camera position and direction to check the target in the current dimension. The camera can travel any distance from the player. If your old configuration has no `cameraDistance` entry, the new default is 15 blocks. Add `"cameraDistance": 6` to keep the old range. Authorized players can see inside containers beyond their character’s line of sight. ContainerPeek does not check land claims or chest locks.

| Setting | Packaged default | Purpose |
| --- | --- | --- |
| `enabled` | `true` | Enable the server plugin's previews |
| `operatorsOnly` | `true` | Restrict previews to operators |
| `maxDistance` | `6` | Character crosshair range, 1–6 blocks |
| `cameraDistance` | `15` | Free Camera crosshair range, 1–15 blocks |
| `intervalTicks` | `2` | Check interval, from 1 to 10 game ticks |

- For multiplayer previews of blocks, entities and bundle contents, use ContainerPeek 1.1.1 on both sides.
- Remote chest contents require the server plugin. Some item frames and shelves can use data already synchronized to the client. Server permissions only govern data sent by this plugin.
- The preview uses textures from the active resource pack and simple colored slots while textures load. The settings UI is in Chinese. Other game and loader versions, mobile devices and consoles are untested.

If a preview is missing, check K, distance, versions and permissions. If single-player works but multiplayer does not, check that the host loaded the Server plugin.

[Build and verification](BUILD.md) · [Third-party notices](THIRD_PARTY_NOTICES.txt)
