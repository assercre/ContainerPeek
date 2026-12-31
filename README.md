<img align="right" src="assets/containerpeek-icon.png" width="96" height="96" alt="准星对准箱子，下方预览钻石、金锭和苹果">

# ContainerPeek · 容器预览

**[下载 3.0.0 测试版](https://github.com/assercre/ContainerPeek/releases/tag/v3.0.0-beta.1)**　[更新内容与按键](CHANGELOG-3.0.0.md)　[测试版源码](https://github.com/assercre/ContainerPeek/tree/beta/3.0.0)

新增范围统计、生物检测、结构生成点 HSA 和同屏布局编辑。测试版适用于基岩版 1.26.60。以下为 2.1 正式版使用说明。

**准星对准箱子，就能看见里面的物品。** 不用开箱，按住 **左 Alt** 还能展开箱子里的潜影盒。转身去找材料前，按 **F8** 把预览留在屏幕上。

[下载 2.1](https://github.com/assercre/ContainerPeek/releases/tag/v2.1.0)　[其他游戏版本](#选择安装包)　[完整功能表](ContainerPeek-功能总表.md)　[反馈问题](https://github.com/assercre/ContainerPeek/issues/new?template=bug_report.yml)　[English](README.en.md)

![准星指向大箱子，预览框显示两半箱子的物品](assets/containerpeek.jpg)

## 对准目标，看看能做什么

| 想解决的问题 | 对准哪里 | 预览里能看到什么 |
| --- | --- | --- |
| 这一箱还能放多少铁锭？ | 箱子、木桶或运输矿车 | 按住 **左 Alt** 指向铁锭，查看同类合计和剩余空间。也可以隐藏空格子或按物品汇总。 |
| 哪个村民占了这张床？ | 床头、床尾或工作站 | 沿连线找到认领者。反过来对准村民能看到职业、床和工作站。**J** 控制村民连线，线宽有四档。 |
| 漏斗里的东西为什么不走？ | 运输线起点的漏斗 | 按 **左 Alt + R** 沿出口追踪，最多查看 31 个漏斗。检查红石锁定、下游空间和环路。 |
| 红石在哪一段没信号？ | 红石粉、中继器或比较器 | 查看信号强度、中继延迟和锁定状态，核对比较器的后方输入、侧面输入和输出。 |
| 作物为什么没长？ | 作物、耕地或瓜茎 | 查看生长阶段、光照、土壤水分和结果空间。对准蜂箱还能看蜜量和采收提示。 |
| 动物还要多久长大？ | 幼崽或成年动物 | 查看成长时间、繁殖食物和冷却。对准正在转化的生物，还能查看转化进度。 |
| 想隔着一段距离看装置？ | 已加载区域中的装置 | 选择内置自由摄像机后按 **F4** 观察。人物留在原地，仍会受伤。 |

以上是 2.1 的默认按键。部分信息要在「进阶设置」的「功能扩展」中开启。联机时，实时库存、村民归属和精确计时需要配套服务端提供数据。

## 箱子里还有潜影盒

**大箱子**的两半合在同一个 9 × 6 面板里。按住 **左 Alt**，把鼠标从潜影盒移进弹出的格子，就能继续往里看。整个过程不会取放物品。

![大箱子中的 54 格物品和右侧展开的潜影盒](assets/double-chest-shulker.png)

<details>
<summary>查看运输矿车中的潜影盒</summary>

对准运输矿车，鼠标停在第二个潜影盒上，右侧就会显示它的内容。

![运输矿车的 27 格物品和第二个潜影盒的内容](assets/chest-minecart-shulker.png)

</details>

## 按自己的习惯设置

**不用 Lamium** 时，从暂停菜单右下角打开「容器预览」。**使用 Lamium** 时，点设置页顶部居中、搜索框左侧的绿色「容器预览」。下方「物品界面」里的同名开关属于 Lamium。

<details>
<summary>查看 Lamium 里的入口位置</summary>

![Lamium 设置页顶部的绿色容器预览按钮](docs/images/lamium-containerpeek-entry.png)

</details>

| 想调整什么 | 在哪里设置 |
| --- | --- |
| 头顶血条 | 在「进阶设置」的「显示和按键」中打开「血条详细设置」。2.1 默认关闭。开启后无需瞄准，可选头顶优先、仅头顶或两处显示，并调整距离、大小、数量和防重叠。 |
| 预览位置和大小 | 点「调整布局」，拖动预览框，滚轮缩放。点「预览对象」里的色块可给某种目标单独配色。 |
| 村民、嘎枝和树心 | 在「连线与动画」里分别开关两类连线，调整颜色、粗细及动画。想查看其他村民时也标出村长床头，可开启「旁看村长床」。 |
| 找到某个开关 | 进入「功能扩展」，按 **Ctrl + F** 搜拼音或英文，也能粘贴中文。共 53 项扩展，鼠标停在选项上可查看说明。 |
| 常用配置 | 在「预设和文件」里单击空卡保存，单击已存卡载入草稿，双击确认覆盖。四张卡都能改名，也能导入、导出本机 JSON。 |

改完回到首页点「保存并完成」。游戏中按 **K** 开关全部预览。信息超过一页时，按住 **左 Alt** 再按 **PgUp / PgDn** 翻页。

## 选择安装包

**Windows x64，基岩版 1.26.60。** 单人只装[个人端](https://github.com/assercre/ContainerPeek/releases/tag/v2.1.0)。联机时服主使用同一版本的服务端。可在 [LeviLauncher 资源目录](https://levimc.org/mods/github.com/assercre/ContainerPeek/)搜索 ContainerPeek，或下载对应的 `.mcmod` 导入游戏实例。

> [!IMPORTANT]
> **新装服务端默认仅管理员能预览。** 先停服并备份，将 ZIP 解压至服务端根目录，保留原配置。模组不校验领地和锁箱权限。关闭 `operatorsOnly` 后，普通玩家也能查看他人的箱子。人物默认距离为 6 格，镜头默认预览距离为 15 格。镜头位置由客户端提供，镜头与人物之间没有距离限制。

| 基岩版 | 下载页 | 个人端与 LL | 服务端与 LL | 服务端目录 | 校验 |
| --- | --- | --- | --- | --- | --- |
| **1.26.60.05** | [2.1](https://github.com/assercre/ContainerPeek/releases/tag/v2.1.0) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.1.0/ContainerPeek-Survival-Client-v2.1.0-MC26.60-Windows-x64.mcmod) · 26.60.14 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.1.0/ContainerPeek-Server-v2.1.0-MC26.60-Windows-x64.zip) · 26.60.7 | mods | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.1.0/SHA256SUMS.txt) |
| **1.26.51.01** | [2.0.7](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.7) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.7/ContainerPeek-Survival-Client-v2.0.7-MC26.51-Windows-x64.mcmod) · 26.51.9 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.7/ContainerPeek-Server-v2.0.7-MC26.51-Windows-x64.zip) · 26.51.9 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.7/SHA256SUMS.txt) |
| **1.26.40.05** | [2.0.6](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.6) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.6/ContainerPeek-Survival-Client-v2.0.6-MC26.40-Windows-x64.mcmod) · 26.40.6 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.6/ContainerPeek-Server-v2.0.6-MC26.40-Windows-x64.zip) · 26.40.6 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.6/SHA256SUMS.txt) |
| **1.26.32.02** | [2.0.5](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.5) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.5/ContainerPeek-Survival-Client-v2.0.5-MC26.32-Windows-x64.mcmod) · 26.32.4 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.5/ContainerPeek-Server-v2.0.5-MC26.32-Windows-x64.zip) · 26.32.4 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.5/SHA256SUMS.txt) |
| **1.26.20.04** | [2.0.4](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.4) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.4/ContainerPeek-Survival-Client-v2.0.4-MC26.20-Windows-x64.mcmod) · 26.20.7 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.4/ContainerPeek-Server-v2.0.4-MC26.20-Windows-x64.zip) · 26.20.7 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.4/SHA256SUMS.txt) |
| **1.26.10.04** | [2.0.3](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.3) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.3/ContainerPeek-Survival-Client-v2.0.3-MC26.10-Windows-x64.mcmod) · 26.10.14 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.3/ContainerPeek-Server-v2.0.3-MC26.10-Windows-x64.zip) · 26.10.14 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.3/SHA256SUMS.txt) |
| **1.21.132.01** | [2.0.2](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.2) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.2/ContainerPeek-Survival-Client-v2.0.2-MC1.21.132-Windows-x64.mcmod) · 1.9.9 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.2/ContainerPeek-Server-v2.0.2-MC1.21.132-Windows-x64.zip) · 1.9.9 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.2/SHA256SUMS.txt) |
| **1.21.124.02** | [2.0.1](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.1) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.1/ContainerPeek-Survival-Client-v2.0.1-MC1.21.124-Windows-x64.mcmod) · 1.8.0-rc.2 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.1/ContainerPeek-Server-v2.0.1-MC1.21.124-Windows-x64.zip) · 1.8.0-rc.2 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.1/SHA256SUMS.txt) |

LL 指 LeviLamina。**2.1 仅适配 1.26.60，也是唯一做过大范围实机测试的游戏版本。** 其余七版使用表中对应的 2.0 系列安装包，建议先备份，在独立世界或测试服试用。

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
