<img align="right" src="assets/containerpeek-icon.png" width="88" alt="容器预览图标">

# ContainerPeek · 容器预览

**对准箱子看库存，锁定线路查故障，框选一片区域测产量。**

Minecraft 基岩版 1.26.60.05 · Windows x64 · 3.0.1 正式版

[下载个人端](https://github.com/assercre/ContainerPeek/releases/download/v3.0.1/ContainerPeek-Survival-Client-v3.0.1-MC26.60-Windows-x64.mcmod)　[下载服务端](https://github.com/assercre/ContainerPeek/releases/download/v3.0.1/ContainerPeek-Server-v3.0.1-MC26.60-Windows-x64.zip)　[操作手册](docs/manual-3.0.md)　[离线手册](https://github.com/assercre/ContainerPeek/releases/download/v3.0.1/ContainerPeek-Manual-zh-CN.html)　[更新说明](CHANGELOG-3.0.1.md)　[English](README.en.md)

![对准大箱子查看两半的物品](assets/containerpeek.jpg)

**3.0.1 修复了切换镜头时锁定丢失的问题。** 对准箱子按 `Y` 固定，再用 `F4` 切换内置镜头，预览会保留。特殊锁定也会保留。[查看操作与限制](docs/manual-3.0.md#02-固定箱子与特殊锁定)

## 第一次使用

1. **单人游戏**只装个人端，需要 LeviLamina 26.60.14。**多人游戏**由服主加装同版本服务端，需要 LeviLamina 26.60.7。其他版本请先[匹配安装包](#选择安装包)。
2. 对准有物品的箱子，按住 **左 Alt** 看详情，鼠标移到潜影盒上可以继续查看。按 **Y** 保留预览，按 **K** 开关预览。
3. 暂停游戏，点「容器预览」。在设置中按 **Ctrl+F** 搜索，也可以到「统一按键设置」修改绑定。旧配置请以游戏内按键为准。

## 你想解决什么问题

| 使用场景 | 第一步 | 进一步查看 |
| --- | --- | --- |
| 箱子里还能放多少铁锭 | 按住左 Alt 指向铁锭 | 同类合计、剩余空间与容量条 |
| 漏斗为什么堵住了 | 对准漏斗按 Shift+Y | 下抽与直行分支、红石锁定、接收容器 |
| 村民认领了哪张床 | 对准村民按 Shift+Y，再按 J 切换连线 | 床、工作站、村庄边界与刷铁机范围 |
| 哪些小麦已经成熟 | 对准作物或耕地按 Shift+Y | 成熟箭头、范围与单独选色 |
| 刷怪塔每小时产出多少 | Ctrl+Shift+I 建立物品统计区 | 按物品筛选、看净增、切换速率单位 |
| 有多少种生物经过 | Ctrl+Shift+M 开启生物检测 | 按种类查看累计到访、当前在场和速率 |
| 结构生成点在哪里 | Ctrl+Shift+H 打开 HSA | 结构边界、坐标列表和西北角 |

## 沿着红石线路找断点

对准红石粉、中继器或比较器按 **Shift+Y**。从青色分叉沿线查看，金色标签是单个中继器的延迟。黄色 0 标出信号衰减到零的位置。灰色虚线表示未通电或读数不明。

![红石路线引导离线绘制示例](assets/redstone-guide.png)

特殊锁定与统计选区分别操作。检查线路时，已选好的统计区域会留在原处。详见[红石、漏斗和农田操作图解](docs/manual-3.0.md#03-查红石漏斗和农田)。

## 测一次刷怪塔产量

1. 打开「高级内容 → 范围统计」，勾选地面掉落物，选择「两点框选」。
2. 用 **Ctrl+Shift+I** 分别点两个对角方块。按 **Ctrl+Shift+N** 可以在同一区域叠加生物数量。
3. 切换到每小时，等采样稳定后读数。按 **Ctrl+Shift+R** 保留范围并重新计时。

物品运出区域会影响净增，采样间隔内消失的掉落物可能漏计。[查看统计口径与计算例子](docs/manual-3.0.md#04-统计刷怪塔的物品和生物)

<details>
<summary>更多实机图 · 箱中潜影盒、运输矿车、Lamium 设置入口</summary>

![大箱子里的潜影盒](assets/double-chest-shulker.png)
![运输矿车中的潜影盒](assets/chest-minecart-shulker.png)
![Lamium 顶部设置入口](docs/images/lamium-containerpeek-entry.png)

</details>

## 选择安装包

**Windows x64，基岩版 1.26.60。** 单人只装[个人端](https://github.com/assercre/ContainerPeek/releases/tag/v3.0.1)。联机时服主使用同一版本的服务端。可在 [LeviLauncher 资源目录](https://levimc.org/mods/github.com/assercre/ContainerPeek/)搜索 ContainerPeek，或下载对应的 `.mcmod` 导入游戏实例。

> [!IMPORTANT]
> 3.0.1 服务端包默认允许普通玩家预览，模组不校验领地和锁箱权限。仅限管理员使用时，请在启动前将 `operatorsOnly` 改为 `true`。先停服并备份，将 ZIP 解压至服务端根目录，保留原配置。

| 基岩版 | 下载页 | 个人端与 LL | 服务端与 LL | 服务端目录 | 校验 |
| --- | --- | --- | --- | --- | --- |
| **1.26.60.05** | [3.0.1](https://github.com/assercre/ContainerPeek/releases/tag/v3.0.1) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v3.0.1/ContainerPeek-Survival-Client-v3.0.1-MC26.60-Windows-x64.mcmod) · 26.60.14 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v3.0.1/ContainerPeek-Server-v3.0.1-MC26.60-Windows-x64.zip) · 26.60.7 | mods | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v3.0.1/SHA256SUMS.txt) |
| **1.26.51.01** | [2.0.7](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.7) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.7/ContainerPeek-Survival-Client-v2.0.7-MC26.51-Windows-x64.mcmod) · 26.51.9 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.7/ContainerPeek-Server-v2.0.7-MC26.51-Windows-x64.zip) · 26.51.9 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.7/SHA256SUMS.txt) |
| **1.26.40.05** | [2.0.6](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.6) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.6/ContainerPeek-Survival-Client-v2.0.6-MC26.40-Windows-x64.mcmod) · 26.40.6 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.6/ContainerPeek-Server-v2.0.6-MC26.40-Windows-x64.zip) · 26.40.6 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.6/SHA256SUMS.txt) |
| **1.26.32.02** | [2.0.5](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.5) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.5/ContainerPeek-Survival-Client-v2.0.5-MC26.32-Windows-x64.mcmod) · 26.32.4 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.5/ContainerPeek-Server-v2.0.5-MC26.32-Windows-x64.zip) · 26.32.4 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.5/SHA256SUMS.txt) |
| **1.26.20.04** | [2.0.4](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.4) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.4/ContainerPeek-Survival-Client-v2.0.4-MC26.20-Windows-x64.mcmod) · 26.20.7 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.4/ContainerPeek-Server-v2.0.4-MC26.20-Windows-x64.zip) · 26.20.7 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.4/SHA256SUMS.txt) |
| **1.26.10.04** | [2.0.3](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.3) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.3/ContainerPeek-Survival-Client-v2.0.3-MC26.10-Windows-x64.mcmod) · 26.10.14 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.3/ContainerPeek-Server-v2.0.3-MC26.10-Windows-x64.zip) · 26.10.14 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.3/SHA256SUMS.txt) |
| **1.21.132.01** | [2.0.2](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.2) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.2/ContainerPeek-Survival-Client-v2.0.2-MC1.21.132-Windows-x64.mcmod) · 1.9.9 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.2/ContainerPeek-Server-v2.0.2-MC1.21.132-Windows-x64.zip) · 1.9.9 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.2/SHA256SUMS.txt) |
| **1.21.124.02** | [2.0.1](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.1) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.1/ContainerPeek-Survival-Client-v2.0.1-MC1.21.124-Windows-x64.mcmod) · 1.8.0-rc.2 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.1/ContainerPeek-Server-v2.0.1-MC1.21.124-Windows-x64.zip) · 1.8.0-rc.2 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.1/SHA256SUMS.txt) |

LL 指 LeviLamina。3.0.1 适配 1.26.60。其他游戏版本请使用表中对应的安装包。

<details>
<summary>旧版兼容性与使用限制</summary>

- 1.26.51、1.26.40 和 1.26.32 通过脚本消息同步。请优先检查切箱刷新和村民连线。
- 1.26.20 和 1.26.10 需先切到第一人称再开内置镜头。
- 1.21.132 的成长暂停和悬停信息有限。
- **1.21.124 风险最高**，依赖候选版加载器。仅支持人物视角和二维物品图，调整视场角后连线和血条可能偏移。

</details>

## 问题反馈

[提交问题](https://github.com/assercre/ContainerPeek/issues/new?template=bug_report.yml)时，请尽量附上**游戏截图**，保留准星、目标和预览框，遮住服务器地址和私人聊天。请注明游戏、模组和 LeviLamina 版本，单机或联机、是否启用 Lamium，以及出现问题前的操作。闪退来不及截图时也可以附日志。

[构建说明](BUILD.md)　[全部下载](https://github.com/assercre/ContainerPeek/releases)

> 本mod全程用ai制作，我只是提供思路，本人神魔都不懂
