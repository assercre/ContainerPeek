# ContainerPeek 2.1 · 基岩版 1.26.60

[完整更新说明与两端下载](CHANGELOG-2.1.0.md) · 四档村民连线、扩展搜索、血条设置、大箱和设置页优化。

# ContainerPeek 2.0.8 · 基岩版 1.26.60

## 生物头顶血条

进入 **进阶设置 → 功能扩展 → 第 4 页「村庄与生物」**，在右栏「优先显示血量」下方打开 **生物头顶血条**，再回到设置主页点「保存并完成」。

- **默认关闭**，右下角预览框和 Lamium 的原有血量设置保持不变。旧配置和四张设置卡都能沿用。
- **开启后**，视野内已加载的动物、怪物和村民会在头顶显示血条，无需瞄准。头顶已绘制时，预览框省去该生物的血量行，其他信息保留。头顶超出画面时，预览框按原设置显示。
- 不为玩家、盔甲架、隐身或已死亡的生物绘制。按 K 关闭整个预览时，头顶血条也会隐藏。
- 头顶血量来自个人端可读取的数据。联机时，服务器未同步的血量可能缺失或延迟。此开关不会向服务器索取整片区域的生物数据。

> [!TIP]
> **性能优化**
>
> 关闭时停止血条扫描。开启后，每 125 毫秒更新一次生物列表，每帧最多做 10 次遮挡检查，再把血条合并绘制。密集区域的血条会分批出现或消失。

## 分版本下载

本次将 8 套个人端和服务端拆分为 8 个正式版本。按游戏版本选择，同一行的两端配套使用。原 2.0.0 文件和标签保留。新装服务端默认仅管理员使用服务端预览，升级请保留原配置。

| 基岩版 | 独立发布页 | 个人端 · LL | 服务端 · LL | 服务端目录 | 校验 |
|---|---|---|---|---|---|
| **1.26.60.05** | [2.0.8](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.8) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.8/ContainerPeek-Survival-Client-v2.0.8-MC26.60-Windows-x64.mcmod) · 26.60.14 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.8/ContainerPeek-Server-v2.0.8-MC26.60-Windows-x64.zip) · 26.60.7 | mods | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.8/SHA256SUMS.txt) |
| **1.26.51.01** | [2.0.7](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.7) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.7/ContainerPeek-Survival-Client-v2.0.7-MC26.51-Windows-x64.mcmod) · 26.51.9 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.7/ContainerPeek-Server-v2.0.7-MC26.51-Windows-x64.zip) · 26.51.9 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.7/SHA256SUMS.txt) |
| **1.26.40.05** | [2.0.6](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.6) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.6/ContainerPeek-Survival-Client-v2.0.6-MC26.40-Windows-x64.mcmod) · 26.40.6 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.6/ContainerPeek-Server-v2.0.6-MC26.40-Windows-x64.zip) · 26.40.6 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.6/SHA256SUMS.txt) |
| **1.26.32.02** | [2.0.5](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.5) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.5/ContainerPeek-Survival-Client-v2.0.5-MC26.32-Windows-x64.mcmod) · 26.32.4 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.5/ContainerPeek-Server-v2.0.5-MC26.32-Windows-x64.zip) · 26.32.4 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.5/SHA256SUMS.txt) |
| **1.26.20.04** | [2.0.4](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.4) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.4/ContainerPeek-Survival-Client-v2.0.4-MC26.20-Windows-x64.mcmod) · 26.20.7 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.4/ContainerPeek-Server-v2.0.4-MC26.20-Windows-x64.zip) · 26.20.7 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.4/SHA256SUMS.txt) |
| **1.26.10.04** | [2.0.3](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.3) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.3/ContainerPeek-Survival-Client-v2.0.3-MC26.10-Windows-x64.mcmod) · 26.10.14 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.3/ContainerPeek-Server-v2.0.3-MC26.10-Windows-x64.zip) · 26.10.14 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.3/SHA256SUMS.txt) |
| **1.21.132.01** | [2.0.2](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.2) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.2/ContainerPeek-Survival-Client-v2.0.2-MC1.21.132-Windows-x64.mcmod) · 1.9.9 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.2/ContainerPeek-Server-v2.0.2-MC1.21.132-Windows-x64.zip) · 1.9.9 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.2/SHA256SUMS.txt) |
| **1.21.124.02** | [2.0.1](https://github.com/assercre/ContainerPeek/releases/tag/v2.0.1) | [.mcmod](https://github.com/assercre/ContainerPeek/releases/download/v2.0.1/ContainerPeek-Survival-Client-v2.0.1-MC1.21.124-Windows-x64.mcmod) · 1.8.0-rc.2 | [.zip](https://github.com/assercre/ContainerPeek/releases/download/v2.0.1/ContainerPeek-Server-v2.0.1-MC1.21.124-Windows-x64.zip) · 1.8.0-rc.2 | plugins | [SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.1/SHA256SUMS.txt) |

1.26.60 是唯一做过大范围实机测试的游戏版本。本次服务端包已在独立 BDS 中验证加载、运行与退出。新头顶血条已通过场景模拟，尚未做详细实机测试。建议留意村民密集区的帧率、快速切换大箱子、拆箱瞬间和长时间停留设置页的表现。

[提交问题与游戏截图](https://github.com/assercre/ContainerPeek/issues/new?template=bug_report.yml)

---

# ContainerPeek 2.0.0 · 容器预览

**Windows x64 · 8 个游戏版本 · 8 套个人端与服务端**

> [!WARNING]
> **推荐使用 1.26.60。只有这个游戏版本做过大范围实机测试。**
>
> 其余 7 个版本的个人端和服务端均未做详细实机测试。**1.21.124 的兼容风险最高**，它依赖候选版加载器，部分显示功能受限。使用旧版前建议先备份存档和配置，联机时先在测试服试用。
>
> 遇到问题请[提交反馈](https://github.com/assercre/ContainerPeek/issues/new?template=bug_report.yml)，**尽量附上出现问题时的游戏截图**，方便按版本排查。

把准星对着大箱子，就能看到 54 格物品和剩余空间。对准村民，可以核对他认领的床、工作站和补货状态。按住 **左 Alt** 展开详情，按 **F8** 固定预览。预览不会打开容器，也不会移动物品。

这一版有 **11 个分类、175 个预览选项、52 项功能扩展**。旧版的四个固定模板改为四张可命名的设置卡，双击已保存的卡片并确认即可覆盖。导入和导出都能自己选择文件位置。

> [!TIP]
> **性能与流畅度优化**
>
> - **村民连线**　合并重复床框，复用村庄统计结果。移除容易卡顿或不显示的旧第 1 档，沿用原来第 2～4 档的绘制方式。
> - **设置界面**　页面静止时复用文字测量和绘制结果，合并相同图标的绘制。切到后台暂停接收输入，回来后保留草稿。
> - **双箱切换**　转向另一组双箱时，先撤掉原箱物品，保留外框等待新内容，最长 200 毫秒。任一侧拆除或配对失效，立即结束等待。
> - **浸水提示**　僵尸和尸壳只在头部所在位置确有水时显示浸水等待。干燥上半砖隔开的水不再触发提示，已开始的转化继续显示。
> - **大箱预览**　箱内物品没有变化时减少重复读取，普通物品只变数量时复用图标。单人预览优先显示外层，悬停再读里面的物品。
> - **切换目标**　同尺寸面板直接换内容，连续扫过铁轨时保持位置。持续低帧率时减少动效，恢复后自动还原。
> - **多人联机**　配套两端优先同步变化的格子，定期补发完整内容。多人同看一个普通容器时可复用当刻读取结果，末影箱等个人容器单独处理。

## 01　箱子里有什么，还能放多少

- **三种视图**　原版格子保留物品位置，隐藏空格方便查看稀疏箱子，物品统计把同类数量合在一起。双箱按完整的 54 格显示。
- **容量与变化**　容量按物品实际堆叠上限计算。按住详情键指向某种物品，可估算还能放多少。格子增减会短暂显示数字并高亮，容量达到 90% 时可提醒，满箱单独标出。
- **多层收纳**　把指针移到潜影盒或收纳袋，再移入里面的格子，数据完整时最多能查看三层。空箱可以自动收起，按住详情键恢复原布局。
- **固定与回看**　默认按 **F8** 固定当前预览，再按一次解除。仅装个人端联机时，可以回看部分亲自打开过的容器。历史快照有来源提示，当前库存以服务端实时数据为准。
- **预览框跟随内容**　保留原版格子和资源包风格。面板底色可跟随潜影盒染色或生物外观变化。修正信标支付格与效果区间距，小面板保留物品和状态图标。
- **大箱拆除保护**　预览期间重新检查方块、相邻箱体和区块状态。一半被拆掉时按剩余单箱更新，目标消失后不再沿用旧双箱的格子。

## 02　村民、床位与交易所

- **从村民找床，从床找人**　查看职业、坐标、村庄人数和编号。框线指向本人认领的床头和工作方块。对准床尾也能反查主人，箭头指回村民。按 **J** 单独切换村民连线。
- **村长只留一个床框**　V1 床头使用自选颜色和皇冠，村庄中心保留坐标，不再额外画橙框。看 V2、V3 时默认只标他们自己的关联目标。需要同时找村长床时，打开「进阶设置 → 功能扩展 → 村庄与生物 → 旁看村长床」。
- **三档连线**　旧第 2、3、4 档依次变成新第 1、2、3 档。旧第 1 档自动用新第 1 档。已保存的配置和设置卡可以继续使用。
- **认领与异常**　区分未认领、区块未加载和暂时无法确认。床和工作站可显示方向、距离、已认领及空闲数量。修正重进世界或村民补位后编号、床位短暂沿用旧数据的问题。V1 按当前认领列表确定，名单变化时可能换人。
- **交易与补货**　显示已生成、已解锁的基础报价、每项剩余交易次数、售罄项数和上次工作时间。「售罄 0/2」表示两项交易都没卖完。能读到补货标记时显示「已补货」或「暂无补货记录」，不再显示「今日剩余未知」。
- **信息多时自动扩展**　职业、床位、工作站、交易、补货等使用独立小图标。面板可扩为两列或三列，仍放不下时按住详情键，配合 **PgUp / PgDn** 翻页。

## 03　漏斗、红石与工作装置

- **漏斗排查**　查看出口方向、锁定状态、堵塞原因、观察期间的收支和传输速率。按 **左 Alt + R** 追踪路线，最多查看 31 个漏斗。无法区分同时收发时显示「传输中」。
- **信号变化**　查看红石信号曲线、脉冲宽度与周期、比较器输入输出、中继器延迟与锁定。活塞可看推送方向与移动状态，侦测器可看检测面、输出面和观察到的触发。
- **轨道与载具**　补充探测铁轨信号、动力铁轨和激活铁轨的通电状态及可用强度、漏斗矿车锁定状态。运输船和运输竹筏分开设置，标题与图标跟随目标。
- **加工与合成**　查看合成器材料、熔炉类燃料余量与烧制估算、酿造进度、营火加工、发射器和投掷器状态。缺料判断和时间估算会随可读数据变化。
- **按钮与压力板**　新增 15 种按钮、17 种压力板的独立开关。按钮显示按下时长，压力板显示检测周期。拉杆、阳光传感器、红石火把、红石灯和红石块也能分别开关。
- **特殊方块**　炼药锅可看液位和药水，堆肥桶可看熟化状态，信标可看效果、基座和支付格。音符盒显示音高、乐器和下方方块，切换到唱片机时减少闪动。蜂巢、蜂箱、耕地和刷怪笼归入「展示与特殊方块」。

## 04　作物、生物与转化计时

- **农场巡查**　查看作物阶段、成熟高亮、光照、上方空间、骨粉提示、耕地湿度及附近水源。可统计同层 9×9 范围内已加载耕地上的作物成熟比例。蜂巢和蜂箱显示蜜量、可读取的蜜蜂数量与采收提示。
- **整株生长**　甘蔗、竹子和海带同时显示高度与生长进度。海带抵达水面时显示满格。南瓜茎区分生长、等待结果和已经结果。
- **动物状态**　幼崽的成长倒计时和状态合在一行，成年后原位切换到繁殖条件、食物、求偶或冷却。补充生命值、效果、主副手、装备、驯服条件与部分掉落参考。长食物清单可按住详情键展开。
- **坐骑与驮箱**　驴、骡和羊驼装箱后再显示驮箱。驴和骡的鞍槽独立放在左侧，右侧保留 5×3 个驮箱格。补充骆驼、炽足兽和僵尸鹦鹉螺等坐骑的装备状态。
- **转化与治疗**　猪灵和猪灵蛮兵的转化状态及时间合成一行。僵尸、尸壳浸水完成后原位切换到转化倒计时。僵尸村民显示虚弱、金苹果提示和净化进度。估算时间带「约」，缺少同步数据时不编造倒计时。
- **优先显示血量**　打开「进阶设置 → 功能扩展 → 第 4 页 · 村庄与生物」，开启右下角的「优先显示血量」，返回设置主页保存。即使 Lamium 已显示目标血量，预览框也会保留血条和当前值／最大值。默认关闭。请保持「预览对象 → 状态显示 → 生物血条」开启。
- **特殊生物**　嘎枝与嘎枝之心可以双向定位，确认绑定后才连线。另有史莱姆与岩浆怪的剩余分裂层数、硫方怪吸收的方块、悦灵复制冷却、鹦鹉羽色、蝙蝠姿态、水生生物状态和傀儡环境提示。
- **生成与自然消失**　两类提示分别开关，图标和条件分行显示。自然消失提示只描述当前规则下的风险。

## 05　设置、预览框与自由摄像机

- **四张自定义设置卡**　进入「进阶设置 → 预设和文件」。单击空卡保存，单击已存卡载入，双击同一张已存卡会弹出「是否覆盖这张设置卡？」。只有点「确认覆盖」才写入，取消或按 Esc 会保留原卡和当前草稿。点铅笔改名，默认也能按 **1～4** 快速载入。
- **本机导入导出**　导出时用 Windows「另存为」选择位置和文件名，导入时自行选择本地 JSON。载入或导入后仍可调整，回主设置页点「保存并完成」生效。
- **布局与外观**　储物、装置、植物、生物可分别调整位置、大小和动画时间。支持避开常用界面、自动透明度、数字与进度条缓动、格子变化高亮。底色可跟随目标、统一指定，或按对象单独设置。
- **颜色与动效**　分别选择村民、村长、普通床头、村长床头、工作方块、嘎枝和嘎枝之心的颜色。动画可关、可选快速或柔和。嘎枝连线独立开关，**J** 只控制村民连线。
- **自由摄像机**　可用内置镜头或 Lamium，自动模式优先使用 Lamium。内置镜头默认用 **F4** 进出。人物准星距离上限为 6 格，镜头预览默认 15 格，可调至 1～64 格。联机还受服务器范围限制。镜头可单独设置布局、描边和快捷键。
- **编辑与保存**　可拖动预览框、缩放或用数值微调，松手自动保存布局。普通设置尚未保存就返回时，可选择保存、不保存或继续修改。
- **语言与操作**　支持简体中文、英语、日语、韩语和越南语。新增悬停说明、未保存提示、按键冲突提示、鼠标侧键、对象收藏与分类折叠。
- **入口调整**　移除「物品搜索」「双箱对比」及对应游戏内功能。「预览对象」仍能按名称或 ID 查找开关。原有日常、生电、仓储、极简和建筑模板由四张设置卡替代，页面不再保留「保存此设置」按钮。

## 06　联机与升级

- **单人世界**　只需安装个人端。联机时，未打开容器的实时库存、完整村庄信息和部分装置读数需要配套服务端。只装个人端仍可查看游戏已同步的信息。
- **同步与兼容**　个人端和服务端协商可用功能。按 **K** 关闭预览时，配套服务端暂停该玩家的查询。切换目标和世界时清理旧状态，失步时重新同步。旧版通道保留基础兼容，完整功能建议两端使用相同版本。联机单包最多接收 24 行扩展信息，长交易列表可能只显示部分内容。
- **性能诊断**　可单独查看预览界面耗时和峰值。个别附加信息读取异常时短暂暂停重试，尽量保留正常的容器内容。

## 选择安装包

**单人只装个人端。** 联机时，玩家装个人端，服主装同一行的服务端。LL 是 LeviLamina 加载器。表中第一列是个人端的完整游戏版本，服务端请选同一行匹配的 BDS 和加载器。

| 游戏版本 | 个人端 · LL | 服务端 · LL | 服务端目录 | 对应源码 |
|---|---|---|---|---|
| **1.26.60.05** | [.mcmod ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Survival-Client-v2.0.0-MC26.60-Windows-x64.mcmod) · 26.60.14 | [.zip ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Server-v2.0.0-MC26.60-Windows-x64.zip) · 26.60.7 | `mods/ContainerPeek/` | [2.0.0](https://github.com/assercre/ContainerPeek/tree/v2.0.0) |
| **1.26.51.01** | [.mcmod ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Survival-Client-v2.0.0-MC26.51-Windows-x64.mcmod) · 26.51.9 | [.zip ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Server-v2.0.0-MC26.51-Windows-x64.zip) · 26.51.9 | `plugins/ContainerPeek/` | [2.0.0-mc26.51](https://github.com/assercre/ContainerPeek/tree/v2.0.0-mc26.51) |
| **1.26.40.05** | [.mcmod ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Survival-Client-v2.0.0-MC26.40-Windows-x64.mcmod) · 26.40.6 | [.zip ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Server-v2.0.0-MC26.40-Windows-x64.zip) · 26.40.6 | `plugins/ContainerPeek/` | [2.0.0-mc26.40](https://github.com/assercre/ContainerPeek/tree/v2.0.0-mc26.40) |
| **1.26.32.02** | [.mcmod ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Survival-Client-v2.0.0-MC26.32-Windows-x64.mcmod) · 26.32.4 | [.zip ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Server-v2.0.0-MC26.32-Windows-x64.zip) · 26.32.4 | `plugins/ContainerPeek/` | [2.0.0-mc26.32](https://github.com/assercre/ContainerPeek/tree/v2.0.0-mc26.32) |
| **1.26.20.04** | [.mcmod ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Survival-Client-v2.0.0-MC26.20-Windows-x64.mcmod) · 26.20.7 | [.zip ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Server-v2.0.0-MC26.20-Windows-x64.zip) · 26.20.7 | `plugins/ContainerPeek/` | [2.0.0-mc26.20](https://github.com/assercre/ContainerPeek/tree/v2.0.0-mc26.20) |
| **1.26.10.04** | [.mcmod ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Survival-Client-v2.0.0-MC26.10-Windows-x64.mcmod) · 26.10.14 | [.zip ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Server-v2.0.0-MC26.10-Windows-x64.zip) · 26.10.14 | `plugins/ContainerPeek/` | [2.0.0-mc26.10](https://github.com/assercre/ContainerPeek/tree/v2.0.0-mc26.10) |
| **1.21.132.01** | [.mcmod ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Survival-Client-v2.0.0-MC1.21.132-Windows-x64.mcmod) · 1.9.9 | [.zip ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Server-v2.0.0-MC1.21.132-Windows-x64.zip) · 1.9.9 | `plugins/ContainerPeek/` | [2.0.0-mc1.21.132](https://github.com/assercre/ContainerPeek/tree/v2.0.0-mc1.21.132) |
| **1.21.124.02** | [.mcmod ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Survival-Client-v2.0.0-MC1.21.124-Windows-x64.mcmod) · 1.8.0-rc.2 | [.zip ↓](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/ContainerPeek-Server-v2.0.0-MC1.21.124-Windows-x64.zip) · 1.8.0-rc.2 | `plugins/ContainerPeek/` | [2.0.0-mc1.21.124](https://github.com/assercre/ContainerPeek/tree/v2.0.0-mc1.21.124) |

[核对 SHA-256](https://github.com/assercre/ContainerPeek/releases/download/v2.0.0/SHA256SUMS.txt) · [LeviMC 模组目录](https://levimc.org/mods/github.com/assercre/ContainerPeek/)

**在 LeviLauncher 中安装**　选择对应的游戏实例，在模组下载页搜索 ContainerPeek，按游戏版本筛选。旧版标签带有 -mc 后缀，可能会显示为预发布。新标签需要等待目录同步。没有看到对应项时，可以从表中下载 .mcmod，导入该实例。不要混装多份。

**升级服务端**　先正常停服并备份，再把对应 ZIP 解压到服务端根目录。1.26.60 使用 mods，其余七版使用 plugins。升级时保留原来的 config 目录，避免覆盖权限、距离和更新间隔。

> [!IMPORTANT]
> **新装服务端默认只允许管理员预览。** 人物距离为 6 格，镜头预览上限为 15 格，每 2 个游戏刻采样。镜头位置由客户端提供，玩家身体与镜头之间没有距离限制。此模组不会校验领地或锁箱权限。将 operatorsOnly 设为 false 会让装有配套个人端的普通玩家查看其他玩家放置的箱子，开放前请确认服务器规则。

## 版本差异与测试范围

16 个安装包都通过了编译和文件校验。1.26.60 做过大范围实机测试，发布的服务端包也在独立的基岩版专用服务器（BDS）上完成了启动、运行和退出检查。其余 7 个版本做过个人端回放和服务端协议模拟，**还没有做详细的实机和联机测试**。

| 游戏版本 | 已知差异 | 建议优先检查 |
| --- | --- | --- |
| **1.26.60**（推荐） | 支持二进制通信和脚本消息 | 快速切换大箱子、预览刚出现时拆箱、村民密集区使用最细连线、长时间停留在设置页 |
| **1.26.51、1.26.40、1.26.32** | 联机使用脚本消息 | 切换大箱子后物品能否及时刷新，村民的床与工作站连线是否指向正确位置 |
| **1.26.20、1.26.10** | 开启内置自由镜头前需切到第一人称 | 进出镜头后，准星、预览目标和连线能否重新对齐 |
| **1.21.132** | 旧接口提供的成长暂停和鼠标悬停信息有限 | 幼年生物的成长提示，以及鼠标悬停时是否出现重复提示 |
| **1.21.124**（兼容风险最高） | 依赖 LeviLamina 1.8.0-rc.2。从暂停菜单进入设置，仅支持人物视角，无自由镜头和独立描边。物品以二维贴图显示，缺图时显示名称和数量 | 连线按默认视场角估算，调整视场角后可能偏移。建议先确认模组能正常加载，再检查物品图标和村民连线 |

上表列出的是建议复测的场景。**目前没有各版本的故障率统计。** 旧版联机均使用脚本消息，实时库存与村民归属需要配套服务端。模组无法让不同游戏版本互通。

## 问题反馈

[填写问题反馈表](https://github.com/assercre/ContainerPeek/issues/new?template=bug_report.yml) 时，请尽量附上**游戏截图**。预览异常请保留准星、目标和预览框，设置问题请截到对应选项。上传前请遮住服务器地址和私人聊天内容。闪退来不及截图也可以提交。

请注明游戏和模组版本、LeviLamina 版本、单机或联机环境、是否启用 Lamium，以及问题发生前的操作，方便按版本整理。

[查看 Lamium 入口截图](https://github.com/assercre/ContainerPeek/blob/v2.0.0/docs/images/lamium-containerpeek-entry.png) · [完整功能表](https://github.com/assercre/ContainerPeek/blob/v2.0.0/ContainerPeek-功能总表.md)


---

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
