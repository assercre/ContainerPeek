# ContainerPeek 2.0.2 · 1.21.132 功能扩展

仅供本地安装验证，适配 Windows x64。个人端使用 .mcmod，服务端使用 .zip。单人世界只需个人端。联机时，未打开容器的实时库存、村庄内部状态、交易和部分红石读数需要配套服务端。单装个人端时只展示游戏已同步的数据或标明来源的历史快照。

## 扩展信息与村庄标记

- 功能扩展共 53 项。旧版编号 01、05 已停用，其余编号沿用原值，原有设置按编号读取。「预览对象」仍可按名称或 ID 搜索。普通大箱仍显示两侧物品。
- 信息少时用小框。内容多时按可用高度向下排，必要时扩成两列或三列。确实放不下时按住详情键再用 PgUp / PgDn 翻页。交易、补货、床位等按组显示小图标。按住详情键也能展开原本按食物类别合并的繁殖提示。
- 单机实体扩展最多保留 512 行，每组列表最多检查 1,024 条记录。联机沿用每包 24 行扩展信息的兼容上限，未传来的数据无法显示。客户端可补充缺失的食物、效果、装备及掉落提示。联机时，只有服务端传来已确认的村长床头才能额外标出它。
- 连线粗细改为三档，依次沿用旧第 2、3、4 档的绘法和宽度。原第 1 档改用新的第 1 档。兼容旧预设，配置文件仍保留 2、3、4 这三个数值。

## 预设和文件

1. 在「进阶设置 → 预设和文件」单击一张「未保存」卡，即可保存当前设置。双击已保存的卡，弹出「是否覆盖这张设置卡？」。点「确认覆盖」写入，点「取消」或按 Esc 保留原内容。
2. 已保存的卡片可点铅笔改名。点击卡片可载入，默认也可以在本页按 1 到 4。四张卡保存在本机配置目录的 `preview-slots.json` 中。
3. 点「导出」选择本机保存位置和文件名。点「导入」选择本机设置 JSON 文件。取消文件选择会保留当前草稿。
4. 载入或导入后可继续调整，返回设置首页点「保存并完成」应用。

## 树心双向定位与预览配色 · HeartPair

- 打开「界面配色」后，甘蔗用浅绿、骆驼用浅棕，潜影盒跟随染色。猫、羊、马、兔子、狐狸、羊驼、青蛙、鹦鹉、美西螈和哞菇可按已同步的外观变色。单独选过的颜色优先，其次是自定义默认色，最后才是自动配色。
- 自动底色比前一版略深。移除标题右边的装饰图案，保留功能图标。工作台仍有 3 × 3 合成网格说明。
- 固定嘎枝后，连线随当前镜头和嘎枝位置更新。对准嘎枝之心可以反向查看绑定的嘎枝，连线两端都有框。树心尚未确认、区块未加载或镜头信息失效时暂不画线。
- 「预览对象 → 状态显示」可分别开关生成规则和防刷掉提示。生成规则默认关闭。启用后，生成和消失条件使用不同图标，条件分行显示。
- 预览对象共 175 项，含友好 35 种、中立 16 种、敌对 37 种。河豚归中立，行商羊驼单列。运输竹筏和运输船分别设置，游戏里的竹筏变种会使用自己的标题、图标和底色。
- 拉杆、阳光传感器、红石火把、红石灯、红石块、按钮、压力板可分别开关。发射器、投掷器等分行显示激活状态和红石输入强度。格子下方的「比较器」表示按库存计算的读数。没有同步电路读数时不会用库存读数顶替。
- 同尺寸预览切换时保留框体，换目标时只更新内容。大、小面板之间平滑过渡。关闭动画后新目标直接显示。
- 嘎枝、监守者、流浪商人和行商羊驼使用各自的消失条件。行商羊驼会区分商人牵引、其他牵引和已脱绳。缺少数据时只提示规则。
- 独立设置在游戏失去焦点时保留画面并暂停交互。关闭面板后，暂停菜单的其他模组入口恢复显示。

## 生物与动画 · MobMotion

- 「预览对象」按友好、中立、敌对分组。村民和僵尸村民分别在友好和敌对里。生物血条与防刷掉提示在「状态显示」。
- 「进阶设置 → 连线与动画」可关闭动画，重新开启会沿用之前的速度。「颜色设置」可分别选择村民、村长、普通床头、村长床头和工作方块的颜色。线条跟随床头或工作方块。村长床头框与普通床头框形状一致，指向村长时保留皇冠。
- 在「进阶设置 → 连线与动画」切换嘎枝与嘎枝之心连线，J 只控制村民连线。对准由嘎枝之心生成的嘎枝，游戏能确认双方的绑定时显示树心坐标、连线和描边。不会把附近的其他树心误当作来源。
- 史莱姆和岩浆怪显示体型，以及沿着一条分支还能分裂几次。大、中、小分别对应两次、一次、不可分裂。硫方怪吸收的方块显示在右下角，按住左 Alt 可查看物品。
- 炽足兽显示鞍的状态。羊驼、行商羊驼、驴和骡子装箱后才显示驮箱。骆驼与骆驼尸壳仅显示鞍槽。僵尸鹦鹉螺需先让骑手离开，再用河豚或河豚桶驯服。驯服后可看鞍和盔甲。
- 豹猫、海龟与青蛙在缺少繁殖计时数据时显示必要条件。悦灵显示复制条件和可读的剩余冷却。鹦鹉显示羽色与驯服状态，蝙蝠显示倒挂或飞行状态。鱼和鱿鱼可查看水中状态，铁、铜、雪傀儡分别提示维修、氧化和环境风险。雪傀儡的温度、头顶遮挡与淋雨情况分开判断。
- 防刷掉提示读取当前世界的持久化标记和消失规则。它只反映自然消失风险，无法保证退出后存档成功，也无法阻止死亡、变形、指令清除等情况。多人游戏需要匹配的服务端才可读取完整数据。
- 动物的状态、装备、血条和提示一起适配面板，切换等大方块只换内容。切到其他程序时，设置面板暂停接收输入。回到游戏后，未保存的修改仍在。

## 动物与方块预览更新

- 动物面板等首批数据一起显示。幼崽在同一行显示「还未成年」和长大倒计时，成年后原位换为繁殖状态。血条单独占一行。开启「进度查询」即可查看动物状态。
- 带箱子的驴和骡子左边单独显示鞍，右边按原顺序摆放 5 列 × 3 行驮箱格。按住左 Alt 可以分别查看鞍和驮箱里的物品。
- 野马、驴和羊驼显示「未驯服」，下方提示驯服条件和繁殖食物。已驯服的动物按实际数据显示繁殖、求偶或冷却状态。数据暂缺时保留状态栏，等同步后更新。
- 蜜蜂显示「花」，鸡显示「种子」，复杂食物列表按种类合并。美西螈的热带鱼桶及其他食物名称跟随模组语言。食物优先取游戏当前定义，原版动物缺失定义时提供常见食物提示，长清单最多显示八项。
- 僵尸和尸壳的浸水进度与转化倒计时共用一行。浸水完成后原位切换为转化剩余时间。优先使用游戏的计时数据。缺失时从首次观察到当前阶段起估算，标有「约」的时间可能偏长。估算结束时等待游戏确认。
- 从音符盒切到唱片机时，短暂保留上一帧预览，等新数据就绪后直接切换。
- 更新信标支付格和效果区间距，固定同类铁轨的预览尺寸。快速换轨时保留面板位置，按新目标刷新通电状态和信号强度。

## 从哪里开始

- 有 Lamium 时从 Lamium 打开「容器预览」。未启用 Lamium 时，从暂停菜单进入。
- 选择「进阶设置」右上角的「功能扩展」。鼠标放在图标、名称或开关上稍停即可查看用法。「预览对象」中不弹出说明。左右箭头或 PgUp、PgDn 翻页。第 8 页「布局与动画微调」可调整各类面板的位置、大小和动画时间。回到主面板点「保存并完成」。
- 默认按 K 开关预览。按住左 Alt 查看详情，配合 R 开关漏斗路线，配合 PgUp、PgDn 翻阅长面板。改过详情键的用户请使用自己绑定的键。
- 联机增量同步需要两端都支持本次协议。安装到已有服务器前请完整备份并正常停服，保留原配置。新装服务端默认仅管理员可用。将 operatorsOnly 设为 false 后，普通玩家也可以预览包括其他玩家箱子在内的普通容器。升级时保留原配置。
- 功能名提供中英文对照。游戏设置支持简中、英语、日语、韩语和越南语。部分物品名和自定义内容保留游戏原文。


## 储物

| 编号 | 功能 | 默认 | 用法和范围 |
|---|---|---|---|
| 02 | 数量变化 · Count changes | 开 | 同一容器内物品增减时短暂显示 +32、−16 等数字。换箱时重新开始计数。 |
| 03 | 还能放多少 · Room for more | 开 | 开启容量条，按住详情键悬停查看。按空格和同类堆叠余量估计，特殊容器的放入规则可能更严格。 |
| 04 | 多层收纳 · Nested storage | 开 | 在预览中把指针从物品移到内层格子，最多读取三层。过大或未同步的数据只显示可用部分。 |
| 06 | 收起空箱 · Collapse empty boxes | 关 | 空箱临时切为紧凑视图。按住详情键可恢复原布局。 |
| 07 | 快满提醒 · Near-full warning | 开 | 容量达到 90% 时显示警示，满箱单独标出。需要开启容量条。 |

## 运输与信号

| 编号 | 功能 | 默认 | 用法和范围 |
|---|---|---|---|
| 08 | 漏斗方向 · Hopper direction | 开 | 显示漏斗出口朝向。 |
| 09 | 堵塞原因 · Blockages | 开 | 检查锁定、无物品、出口容器、剩余空间和可放入的槽位。未加载时给出说明。 |
| 10 | 漏斗收支与速率 · Hopper I/O and rates | 开 | 连续对准同一漏斗时累计可见输入和输出件数，另显示每分和每小时的速率估算。开始时已有的物品不计入。切换目标后重新计数。库存非空且保持不变时，每观察到一次未锁定的传输冷却重启，估算输入和输出各一件。含估算的数字用「约」标明。手动增减也会计入，采样间漏过的传输无法补算。 |
| 11 | 信号曲线 · Signal history | 关 | 保留对准期间最近约 2 秒的 40 个采样点，切换目标后重新记录。 |
| 12 | 脉冲周期 · Pulse timing | 关 | 捕获到完整上升沿和下降沿后估算脉宽。两次上升沿间隔给出周期和频率，短脉冲可能漏采。 |
| 13 | 比较器输入输出 · Comparator I/O | 开 | 显示后侧和侧面输入、工作模式与输出。 |

## 工作装置

| 编号 | 功能 | 默认 | 用法和范围 |
|---|---|---|---|
| 14 | 活塞推送 · Piston movement | 开 | 显示方向和状态，移动时读取实际推动列表，静止时只估算正前方。黏液块、蜂蜜块的分支不猜数量。 |
| 15 | 侦测器方向 · Observer direction | 开 | 显示检测与输出方向，只统计观察到的触发。首次看到通电不当成一次新触发。 |
| 16 | 合成材料 · Crafting ingredients | 开 | 读取合成器已有材料和配方。缺料判断依赖近期看到的同布局有效配方，可合成次数按输入数量估算。 |
| 17 | 燃料与烧制 · Fuel and smelting | 开 | 估算剩余燃料能烧多少，满足条件时显示烧完所需时间，提醒成品已满。 |
| 18 | 探测铁轨信号 · Detector rail signal | 开 | 显示探测铁轨信号。动力和激活铁轨保留状态和强度，不再扫描通电区段。 |
| 19 | 追踪漏斗路线 · Follow hoppers | 开 | 详情键 + R 开关路线。最多追踪 31 个漏斗，区分锁定、环路、阻断和抵达容器。 |

## 村庄与生物

| 编号 | 功能 | 默认 | 用法和范围 |
|---|---|---|---|
| 20 | 村民补货 · Restocking | 开 | 显示工作站、上次工作时间和售罄项数。能读取补货标记时显示「已补货」或「暂无补货记录」。本版没有可核实的当日剩余补货次数。 |
| 21 | 交易列表 · Trade offers | 关 | 显示已生成、已解锁的基础报价及剩余次数。不会触发交易或生成新报价。 |
| 22 | 村庄中心 · Village center | 开 | 显示村庄中心坐标，保留半格精度。对准村民时不额外画橙框。V1 床头保留自选颜色和皇冠。 |
| 23 | 村庄统计 · Village overview | 关 | 统计村民和床、工作站的认领与空闲情况。大村庄超出扫描上限时标为局部。 |
| 24 | 认领异常 · Missing claims | 开 | 区分没有认领和区块未加载，幼年等不需要工作的村民不报缺工作站。 |
| 25 | 床与工作方向 · Bed and job directions | 开 | 显示村民到床头和工作站的相对 X、Y、Z 位移及直线距离。 |
| 53 | 旁看村长床 · Show chief’s bed | 关 | 在「功能扩展 → 村庄与生物」开启。村民连线和床预览都开启时，瞄准 V2、V3 等村民也可标出已确认的村长床头。直接看 V1 不受影响。 |
| 26 | 繁殖条件 · Breeding needs | 开 | 繁殖食物按模组语言分行显示。需要驯服时显示实际状态，需要满血时仅在受伤后提示。 |
| 27 | 生物效果 · Status effects | 开 | 显示可读的效果、等级和剩余时间。 |
| 28 | 生物装备 · Mob equipment | 开 | 显示能手持物品的生物的主手、副手和实际装备，名称跟随模组语言。 |
| 29 | 掉落物参考 · Possible drops | 关 | 只为部分会持物的生物提供常见掉落参考。 |
| 54 | 优先显示血量 · Keep health in preview | 关 | 即使 Lamium 已显示目标血量，ContainerPeek 也保留血条和数值。需开启「预览对象 → 状态显示 → 生物血条」。 |
| 55 | 生物头顶血条 · Overhead health bars | 关 | 在可见生物头顶显示血条，无需瞄准。已在头顶绘制的血条会从预览框省去。联机数据以客户端收到的血量为准。 |

## 种植与采收

| 编号 | 功能 | 默认 | 用法和范围 |
|---|---|---|---|
| 30 | 成熟高亮 · Highlight ripe crops | 开 | 可采收的成熟作物显示绿色高亮和勾号。甘蔗单节进度不会误判为整株成熟。 |
| 31 | 生长条件 · Growing conditions | 开 | 展示光照及适用的上方空间、生长条件。 |
| 32 | 耕地水分 · Farmland moisture | 开 | 显示耕地湿度和附近水源情况，区块缺失时标记未知。 |
| 33 | 骨粉提示 · Bone meal tips | 开 | 根据当前方块状态显示骨粉提示，不消耗物品。 |
| 34 | 蜂巢采收 · Hive harvest | 开 | 显示蜜量、蜂巢内可读的蜜蜂数量和满蜜采收提示。 |
| 35 | 附近作物统计 · Nearby crops | 关 | 统计同层 9×9 范围已加载耕地上的作物成熟比例，局部统计有标记。 |

## 布局与特效

| 编号 | 功能 | 默认 | 用法和范围 |
|---|---|---|---|
| 36 | 避开常用界面 · Avoid HUD zones | 开 | 预留快捷栏和左上角常用区域。无法识别所有第三方悬浮窗口。 |
| 37 | 数字缓动 · Smooth counters | 开 | 格子数量与信号读数短暂平滑变化，同尺寸面板不做缩放。 |
| 38 | 进度条缓动 · Smooth bars | 开 | 平滑更新容量条、生长进度条和血条。 |
| 39 | 变化格闪光 · Flash changed slots | 开 | 变化格短暂高亮，随后淡出。 |
| 40 | 自动调透明度 · Auto opacity | 关 | 根据人物附近的环境亮度微调面板不透明度，保留手动设置作为基准。 |
| 41 | 按住才看详情 · Hold for details | 关 | 平时收起附加信息，按住详情键展开。容器默认隐藏空格。 |
| 42 | 分类布局 · Category layouts | 关 | 储物、装置、植物和生物可分别设置 X、Y 与大小。摄像机独立布局开启时优先使用镜头配置。 |
| 43 | 自定动画时间 · Custom timings | 开 | 第 8 页调整入场缩放、变形和切换保留时间。设为 0 可取消相应过渡。 |
| 44 | 自定义设置快捷恢复 · Quick slot recall | 开 | 在「预设和文件」页按 1 到 4 载入已保存的设置。关闭后仍可点击卡片。 |

## 运行与联机

| 编号 | 功能 | 默认 | 用法和范围 |
|---|---|---|---|
| 45 | 智能刷新 · Adaptive refresh | 开 | 稳定的大型容器降低重读频率，活动设备保留快速更新。 |
| 46 | 复用图标 · Reuse icons | 开 | 已缓存的普通同类堆叠只变数量时复用图标。特殊物品保留单独处理。 |
| 47 | 低帧率减动效 · Reduce motion at low FPS | 开 | 连续低帧率时减少过渡，简化村庄框的边缘平滑。连线、箭头始终保留平滑，帧率恢复后还原。单次卡顿不触发。 |
| 48 | 联机增量同步 · Network deltas | 开 | 新两端协商后仅传变化的格子，定期补发完整数据，失步会重新同步。 |
| 49 | 共享公共容器读取 · Share public reads | 开 | 同一游戏刻内，权限和目标校验通过后，共用符合条件的普通容器读取结果。末影箱等个人容器除外。 |
| 50 | 切换世界清缓存 · Clear on world exit | 开 | 退出世界时清理目标、路线和采样。开启后额外释放布局与诊断缓存，基础隔离始终保留。 |
| 51 | 长时性能检测 · Performance monitor | 关 | 开启后在左上角按 30 秒统计本模组 HUD 耗时均值、峰值及超过 2 毫秒的次数。 |
| 52 | 异常冷却 · Error cooldown | 开 | 可捕获的读取异常会短暂退避约 750 毫秒，避免同一目标反复报错。 |

## 本地验证

使用 26.60 的客户端与服务端 SDK 构建，配套模拟覆盖菜单、容器、界面布局、村庄、作物、红石、摄像机和协议。54 格满箱单格变化的协议样例中，完整载荷 1,221 字节，增量载荷 67 字节，不计两者相同的订阅头。此项只说明该样例的载荷大小。独立基岩版测试服已实际加载服务端，并在隔离世界中核对数据。个人端画面、Lamium 交互和多人联机仍需进游戏确认。详见同目录的《ContainerPeek-逐项验收》。

## Animal and block previews

The object list groups mobs by disposition. Use the animation switch in Links and Animations for instant updates. Villager colors lets you change five outlines independently. Lines inherit the color of the bed or job site. Creaking Heart links have a separate switch under Links & motion. J toggles villager links only.

Slimes and magma cubes show the remaining split generations. Sulfur cubes display their absorbed block at the bottom right. Llamas, donkeys and mules only show storage when carrying a chest. Striders show saddle status. Tamed zombie nautiluses show saddle and armor slots.

Animal panels now include species-specific breeding, duplication, swimming, shelter and repair details. The persistence indicator reports natural despawn risk only. Server-only data requires the matching server plugin. Switching away from the game pauses the settings overlay and preserves the draft.

Enable Progress to see a young animal’s growth timer. The same row shows breeding or taming status once it grows up. Health has its own row. Taming requirements and food hints appear below the health bar. Food names follow the selected language, with up to eight examples for longer lists.

Donkeys and mules carrying a chest show the saddle on the left and 15 cargo slots on the right in three rows of five. Hold Left Alt to inspect each slot. When switching from a note block to a jukebox, the previous preview stays visible briefly while the new data arrives.

Zombies and husks use one row for soaking progress, then for the time left to transform. Estimates start when a phase is first observed and can overstate the time left. Live readings take priority. The beacon payment slot sits inside the panel, and rail previews keep a stable size as signal readings arrive.

## Quick start

Open ContainerPeek from Lamium or the pause menu. Open Advanced settings and select the tools page in the top right. Page 8 contains item search, category layouts and transition timings. Return to the main settings panel to save.

Use K to toggle the HUD. Hold the inspect key (Left Alt by default) and press C to compare a chest snapshot with a second container, R to trace a hopper chain, or PgUp and PgDn to read more details. Press the same combination again to clear the snapshot or route. Single-player needs only the client. A compatible server is required for live inventories and server-only details in multiplayer. The bundled server configuration allows all participating players to inspect ordinary chests. Set `operatorsOnly` to `true` for an operator-only server.
