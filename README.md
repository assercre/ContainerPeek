> 本mod全程用ai制作，我只是提供思路，本人神魔都不懂

# ContainerPeek 1.1.1 · Minecraft Bedrock 26.51

[简体中文](#简体中文) · [English](#english)

## 简体中文

此分支适用于 Windows x64 上的基岩版 **26.51** 和 LeviLamina **26.51.9**。当前使用 26.60 的玩家请前往 [26.60 首选下载](https://github.com/assercre/ContainerPeek#readme)。

| ContainerPeek 1.1.1 | 测试状态 |
| --- | --- |
| [26.51 个人生存版 ↓](https://github.com/assercre/ContainerPeek/releases/download/v1.1.1/ContainerPeek-v1.1.1-MC26.51-Survival-Client-Windows-x64.mcmod) | **个人端已测试**，界面和预览模拟测试通过 |
| [26.51 服务器版 ↓](https://github.com/assercre/ContainerPeek/releases/download/v1.1.1/ContainerPeek-v1.1.1-MC26.51-Server-Windows-x64.zip) | **服务端未测试**，仅完成编译和包校验 |

**单人只装生存版。** 退出游戏，在 LeviLauncher 里选 26.51 实例，通过「管理模组」导入 `.mcmod` 文件。启用后进入世界，对准箱子就能看到物品格。左 Alt 查看详情，K 切换预览。按 Esc 可在暂停菜单右下角打开「容器预览」。安装了兼容的 `Lamium` 后，设置入口在 `Lamium` 菜单内。

**联机需要两端配套。** 服主先正常停服并备份服务器，保留已有配置，再将服务器版解压至 26.51 服务端根目录。按该版本的标准目录，插件位于 `plugins/ContainerPeek/`。确认该目录与 `LeviLamina` 同级。其他玩家各自装生存版。26.51 配套包使用脚本消息传输预览数据，无需另装行为包。

**预览范围与权限**　人物准星默认 6 格，`Lamium` 自由摄像机默认 15 格。关闭预览后停止预加载和重试。服务端 `config/config.json` 中的 `maxDistance` 控制人物范围，`cameraDistance` 控制镜头范围。默认 `operatorsOnly` 为 `true`。镜头与人物之间不限距离。若允许普通成员预览，其他玩家的箱子也可能被查看。插件不检查领地和锁箱权限。

**验证范围**　客户端使用 26.51.1 的本地实例构建，已通过界面与预览模拟测试。两端均完成编译、链接和安装包校验。尚未进游戏验证，未启动 26.51 服务端，未实测联机及 `Lamium` 联动。

## English

This Windows x64 build targets **Bedrock 26.51** with **LeviLamina 26.51.9**. Use matching 26.51 packages on both sides. For Bedrock 26.60, use the [primary downloads](https://github.com/assercre/ContainerPeek/blob/main/README.en.md).

| ContainerPeek 1.1.1 | Test status |
| --- | --- |
| [26.51 Survival Client ↓](https://github.com/assercre/ContainerPeek/releases/download/v1.1.1/ContainerPeek-v1.1.1-MC26.51-Survival-Client-Windows-x64.mcmod) | **Client tested**. UI and preview simulations passed. |
| [26.51 Server ↓](https://github.com/assercre/ContainerPeek/releases/download/v1.1.1/ContainerPeek-v1.1.1-MC26.51-Server-Windows-x64.zip) | **Server untested**. Build and package checks only. |

**Single-player** requires only the Survival Client. Close Minecraft, select your 26.51 instance in LeviLauncher and import the `.mcmod` file under Manage Mods. Enable ContainerPeek and aim at a chest to see its contents. Hold Left Alt to inspect slots and press K to toggle previews. Open 容器预览 in the pause menu or use the settings in `Lamium` when a compatible build is active.

**Multiplayer** requires the companion Server ZIP and a Survival Client for each participating player. Stop the server normally, back it up, keep the existing configuration and extract the ZIP into the server root. The standard 26.51 path is `plugins/ContainerPeek/`, alongside `LeviLamina`. The two builds exchange preview data through script messages. No behavior pack is required.

**Range and permissions** default to six blocks for the player and 15 for `Lamium` Free Camera. Turning previews off stops texture preloads and retries. Configure `maxDistance` and `cameraDistance` in the server plugin’s `config/config.json`. Only operators can preview by default. The camera can travel any distance from the player. With `operatorsOnly` set to `false`, members can inspect other players’ chests. The plugin does not check land claims or chest locks.

**Verification** includes a client build against a local 26.51.1 instance, simulated UI and preview checks, and build and package checks on both sides. In-game behavior, server startup, multiplayer and `Lamium` integration have not been tested on 26.51.
