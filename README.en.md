> This mod was made entirely with AI. I just supplied the ideas. I don’t know how to code any of this.

# ContainerPeek 1.1.1 · Minecraft Bedrock 26.51

[简体中文](README.md) · **English**

This Windows x64 build targets **Bedrock 26.51** with **LeviLamina 26.51.9**. Use matching 26.51 packages on both sides. For Bedrock 26.60, use the [primary downloads](https://github.com/assercre/ContainerPeek/blob/main/README.en.md).

| ContainerPeek 1.1.1 | Test status |
| --- | --- |
| [26.51 Survival Client ↓](https://github.com/assercre/ContainerPeek/releases/download/v1.1.1/ContainerPeek-v1.1.1-MC26.51-Survival-Client-Windows-x64.mcmod) | **Client tested**. UI and preview simulations passed. |
| [26.51 Server ↓](https://github.com/assercre/ContainerPeek/releases/download/v1.1.1/ContainerPeek-v1.1.1-MC26.51-Server-Windows-x64.zip) | **Server untested**. Build and package checks only. |

**Single-player** requires only the Survival Client. Close Minecraft, select your 26.51 instance in LeviLauncher and import the `.mcmod` file under Manage Mods. Enable ContainerPeek and aim at a chest to see its contents. Hold Left Alt to inspect slots and press K to toggle previews. Open 容器预览 in the pause menu or use the settings in `Lamium` when a compatible build is active.

**Multiplayer** requires the companion Server ZIP and a Survival Client for each participating player. Stop the server normally, back it up, keep the existing configuration and extract the ZIP into the server root. The standard 26.51 path is `plugins/ContainerPeek/`, alongside `LeviLamina`. The two builds exchange preview data through script messages. No behavior pack is required.

**Range and permissions** default to six blocks for the player and 15 for `Lamium` Free Camera. Turning previews off stops texture preloads and retries. Configure `maxDistance` and `cameraDistance` in the server plugin’s `config/config.json`. Only operators can preview by default. The camera can travel any distance from the player. With `operatorsOnly` set to `false`, members can inspect other players’ chests. The plugin does not check land claims or chest locks.

**Verification** includes a client build against a local 26.51.1 instance, simulated UI and preview checks, and build and package checks on both sides. In-game behavior, server startup, multiplayer and `Lamium` integration have not been tested on 26.51.
