> This mod was made entirely with AI. I just supplied the ideas. I don’t know how to code any of this.

# ContainerPeek

[简体中文](README.md) · **English** · [Release notes](CHANGELOG.md)

Aim at a chest to see what's inside. Hold **Left Alt** to move the pointer over a slot and inspect an item. Release the key to look around again. Looking away dismisses the preview. The preview never opens the container or moves items.

## Downloads

| Package | Install on | Tested on Windows x64 |
| --- | --- | --- |
| **[Survival · Player client 1.9.8 ↓](https://github.com/assercre/ContainerPeek/releases/download/v1.9.8/ContainerPeek-Survival-Client-1.9.8-Windows-x64.mcmod)** | Each player's PC, including single-player | Bedrock 1.26.60.05 · LeviLamina 26.60.14 |
| **[Server · Dedicated server 1.3.0 ↓](https://github.com/assercre/ContainerPeek/releases/download/v1.9.8/ContainerPeek-Server-1.3.0-Windows-x64.zip)** | The server host | BDS 1.26.60.6 · LeviLamina 26.60.7 |

**Single-player** only needs the Survival client. **Multiplayer** needs the Server plugin on the host and the Survival client on each PC that uses previews. The client also works in Creative. Both builds are part of [release v1.9.8](https://github.com/assercre/ContainerPeek/releases/tag/v1.9.8) and have independent version numbers.

## Installation

### Survival client

1. In [LeviLauncher](https://github.com/LiteLDev/LeviLauncher), select the Bedrock instance and check the LeviLamina version against the table. Close Minecraft.
2. Open **Manage Mods** for that instance, choose **Import Resources** and select the downloaded `.mcmod` file. Enable ContainerPeek.
3. Start a world or join a compatible server. Stand a few blocks away from a chest with items and point the crosshair at it.

### Dedicated server

1. Enter `stop` in the console. Wait for shutdown and back up the server directory. When updating, keep a copy of `mods/ContainerPeek/config/config.json`.
2. Extract the Server ZIP into the server root. Check that `mods/ContainerPeek/ContainerPeek.dll` and its sibling `manifest.json` exist. Restore the saved configuration if upgrading.
3. Review the permission settings below, start the server and test with a player who has the client installed.

Alternatively, use [lip](https://levimc.org/lip/) in a server directory with the matching LeviLamina version. Choose one installation method.

```powershell
lip install github.com/assercre/ContainerPeek@1.9.8
```

## Controls and layout

| Action | Result |
| --- | --- |
| Aim at a container | See its icon, name, item counts and durability bars. Both halves of a double chest share one continuous 9×6 grid, including at the seam. |
| Hold Left Alt and hover | Inspect names, durability, enchantments and lore. Hover over a shulker box or bundle to see one level inside. |
| Press K | Toggle previews. Rebind under 开关键. Ctrl, Shift and Alt combinations are supported. |
| Open your inventory or a chest | Hover over a shulker box to see its grid without Left Alt. Normal pickup animations remain enabled. |

**Standalone** — Press Esc in a world and choose 容器预览 (Container Preview) at the bottom right. Open 调整布局 (Edit Layout), switch sample containers, drag to move and scroll to scale. Positions save on release. 保存并完成 (Save and Finish) returns to the pause menu. For numeric fields, drag horizontally, scroll or click to type. Enter confirms, Esc cancels and Shift speeds up adjustments.

**With Lamium** — Tested with Lamium 0.11.0. Press L and select 容器预览 to the left of the search box. In HUD 布局 (HUD Layout), select the preview, switch samples, drag or scale it. The standalone button is hidden while Lamium is active. ContainerPeek checks for conflicting shortcuts and keeps its settings separate. Lamium handles inventory previews for shulker boxes and bundles.

## What you can inspect

- **Storage and transport** — Chests, trapped chests, barrels, shulker boxes, hoppers, dispensers and droppers. Ender chests only show the viewer's items.
- **Processing and displays** — Furnaces, blast furnaces and smokers show input, fuel, flame, progress and output. Also supports normal and glow item frames, shelves, chiseled bookshelves, jukeboxes, lecterns, campfires and decorated pots.
- **Entities** — Chest and hopper minecarts, chest boats and rafts, chested donkeys and llamas, and armor stands. Other players' inventories are excluded.
- **Nested items** — Shulker boxes keep all 27 slots. Bundles can show up to 64 stacks. Only data available from the game or server can be displayed. Previewing a loot container never generates its loot.

## Server permissions and compatibility

**The public Server download defaults to operators only.** Edit `mods/ContainerPeek/config/config.json` on the server. With `"operatorsOnly": false`, every player with the client can see inside nearby containers, including other players' chests. ContainerPeek does not check land claims or chest locks.

| Setting | Packaged default | Purpose |
| --- | --- | --- |
| `enabled` | `true` | Enable the server plugin's previews |
| `operatorsOnly` | `true` | Restrict previews to operators |
| `maxDistance` | `6` | Range in blocks, from 1 to 6 |
| `intervalTicks` | `2` | Check interval, from 1 to 10 game ticks |

- Client 1.9.8 can display basic containers from Server 1.2.0. Server 1.3.0 adds support for more blocks, entities and bundle contents in multiplayer.
- Remote chest contents require the server plugin. Some item frames and shelves can use data already synchronized to the client. Server permissions only govern data sent by this plugin.
- The preview uses textures from the active resource pack and simple colored slots while textures load. The settings UI is in Chinese. Other game and loader versions, mobile devices and consoles are untested.

If a preview is missing, check K, distance, versions and permissions. If single-player works but multiplayer does not, check that the host loaded the Server plugin.

[Build and verification](BUILD.md) · [Third-party notices](THIRD_PARTY_NOTICES.txt)
