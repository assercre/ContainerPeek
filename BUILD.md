# 构建 ContainerPeek 3.0.0 · 1.26.60

[简体中文](README.md) · [English](README.en.md)

此标签针对 Windows x64，个人端依赖 LeviLamina 26.60.14，服务端依赖 26.60.7。其他游戏版本请从 README 表格中选择匹配的源码标签。模组内部版本均为 3.0.0，lip 测试版清单版本为 3.0.0-beta.1。

在 Windows 上安装 Python 3.11 或更新版本、Visual Studio 2022 C++ 生成工具、Clang-cl 和 Windows SDK。将 BEDROCK_CLIENT 与 BEDROCK_SERVER 分别指向已有匹配加载器的实例根目录。个人端应有 mods/LeviLamina，服务端应有 mods/LeviLamina，各自提供该版本的 bedrock_runtime_data。

Use the Git tag that matches the game. Set the two environment variables to the corresponding instance roots. Run only the command for the side you need. The last command packages both compiled DLLs.

~~~powershell
python -B build.py client "$env:BEDROCK_CLIENT"
python -B build.py server "$env:BEDROCK_SERVER"
python -B package.py
~~~

依赖在 dependencies.json 中锁定并校验。构建只写入本地 .build 与 dist 目录。个人端和服务端共用 src，编译时分别选择对应的 SDK 和平台宏。主分支提供菜单、预览与协议回归测试。旧版本的界面夹具需要相应的 SDK 模拟接口。

Dependencies are pinned and verified. Both targets build from src with their respective SDKs. The build never writes to the installation. This tag builds the client and server for Bedrock 1.26.60. Both manifests use 3.0.0. The lip prerelease is 3.0.0-beta.1.


构建后可运行本地检查。完整检查需拉取历史标签。

~~~powershell
python -B tests/run_offline.py --jobs 4 --instance "$env:BEDROCK_CLIENT" --history .
~~~
