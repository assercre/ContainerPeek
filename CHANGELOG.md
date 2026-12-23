# 更新记录 · Changelog

## 1.1.1 · Minecraft Bedrock 26.60 / 26.51

[下载 · Download](https://github.com/assercre/ContainerPeek/releases/tag/v1.1.1) · [中文指南](README.md) · [English guide](README.en.md)

首选下载为 **26.60**。新增 [26.51 兼容版](https://github.com/assercre/ContainerPeek/tree/compat/26.51)，模组版本仍为 **1.1.1**。26.51 个人端已通过界面和预览模拟测试，服务端未测试。

### 生存版 · 客户端

- `Lamium` 自由摄像机的预览距离从 6 格增加到 **15 格**。人物准星仍为 6 格。
- 按 **K** 或在设置里关闭预览后，停止预加载贴图和重试，跳过本地容器采样和联机预览内容解码。重新开启后，游戏准星可见时恢复预加载。
- 镜头静止时，准星和白色描边共用命中结果，减少重复检测、展示架读取和镜头位置发送。移动或转动镜头时重新判断目标。

### 服务器版

- 新增 `cameraDistance`，可设为 1 至 15 格。旧配置没有此项时默认 **15**。想保留旧版 6 格范围，可添加 `"cameraDistance": 6`。`maxDistance` 只控制人物准星。
- 减少同一区块内的重复查询，以及对未变化的收纳袋内容的重复检查。权限默认仍为仅管理员。

<details>
<summary>English</summary>

**26.60** remains the primary download. The [26.51 builds](https://github.com/assercre/ContainerPeek/tree/compat/26.51#english) share the **1.1.1** mod version. Client UI and preview simulations passed on the 26.51 build. The 26.51 server build is untested.

### Survival Client

- `Lamium` Free Camera can now preview targets up to **15 blocks** away, up from six. Your character’s crosshair still reaches six blocks.
- Switching previews off with **K** or in settings stops texture preloading and retries. The client also skips local container sampling and decoding incoming previews. Preloading resumes when previews are enabled and the in-game crosshair is visible.
- The crosshair and white outline share a hit test. A stationary camera triggers fewer ray casts, shelf reads and position updates. Moving or turning the camera refreshes the target.

### Server

- The new `cameraDistance` setting accepts 1–15 blocks and defaults to **15** even with an older config. Add `"cameraDistance": 6` to keep the previous range. `maxDistance` now applies only to the character’s aim.
- Reduced repeated chunk lookups and checks on unchanged bundle contents. The default permission remains operators only.

</details>

## 1.1.0 · Minecraft Bedrock 26.60

[下载 · Download](https://github.com/assercre/ContainerPeek/releases/tag/v1.1.0) · [中文指南](README.md) · [English guide](README.en.md)

- 新增 `Lamium` 自由摄像机支持。屏幕中心显示准星，选中的方块有白色描边。关闭镜头后恢复人物准星。
- 单人和联机都按镜头前方的第一个目标预览，默认范围 6 格。联机需要两端更新到 1.1。
- 服主请核对 `operatorsOnly`。镜头可以远离人物，已获授权的玩家可以查看人物视线外、已加载的容器。

<details>
<summary>English</summary>

- Added support for `Lamium` Free Camera with a centered crosshair and white block outline. Turning it off restores the player’s aim.
- In solo and multiplayer worlds, the first target in front of the camera determines the preview. The default range is six blocks. Update both packages to 1.1 for multiplayer.
- Server hosts should review `operatorsOnly`. The camera can travel any distance from the player, so authorized players can preview loaded containers outside their character’s line of sight.

</details>

## 1.0.0 · Minecraft Bedrock 26.60

[下载 · Download](https://github.com/assercre/ContainerPeek/releases/tag/v1.0.0) · [中文指南](README.md) · [English guide](README.en.md)

首个公开版本。对准容器即可预览，按住左 Alt 查看物品详情。支持单人和配套服务器，预览框可独立调节，也可在 `Lamium` 的 HUD 布局中移动和缩放。

<details>
<summary>English</summary>

First public release. Aim at a container to preview its contents and hold Left Alt to inspect individual items. Play solo or connect to a server with the companion plugin. Move and resize the preview using the built-in controls or the HUD Layout editor in `Lamium`.

</details>
