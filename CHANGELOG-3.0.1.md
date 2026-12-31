## 容器预览 3.0.1 · 切换灵魂出窍时保留锁定

修复了进入自由镜头、等待首帧或返回人物视角时，已固定的物品列表和特殊锁定被清空的问题。内置镜头和 Lamium 自由镜头共用这项修复。

### 怎么试

- **固定箱子**　对准箱子，等物品列表出现后按 `Y`。按 `F4` 进入内置镜头，再按一次返回。两次切换后都应保留固定的列表，再按 `Y` 解除。
- **检修装置**　对准漏斗或红石粉按 `Shift+Y`，切换镜头。原目标继续锁定，已联动固定的预览也会保留。改过按键时以「统一按键设置」为准。

固定的库存是快照。目标消失、区块卸载、跨维度或退出世界时，原有的失效检查仍然生效。

### 安装与说明

适用于 Windows x64 基岩版 1.26.60.05。退出游戏后更新个人端 `.mcmod`（LeviLamina 26.60.14）。独立服使用服务端 `.zip`（LeviLamina 26.60.7）。升级前先备份，保留原配置。

> 服务端包默认允许普通玩家预览，不检查领地和锁箱权限。仅限管理员预览时，请在启动前将 `operatorsOnly` 设为 `true`。

[在线操作手册](https://github.com/assercre/ContainerPeek/blob/v3.0.1/docs/manual-3.0.md) · [可打印的离线手册](https://github.com/assercre/ContainerPeek/releases/download/v3.0.1/ContainerPeek-Manual-zh-CN.html) · [3.0.0 功能介绍](https://github.com/assercre/ContainerPeek/releases/tag/v3.0.0)

本次验证包括两端编译和离线回归测试。尚未在游戏内实测切换镜头。
