# 构建和校验 · Build and verify

[简体中文](README.md) · [English](README.en.md)

此分支构建基岩版 **26.60** 的首选安装包。基岩版 **26.51** 请使用 [兼容分支的构建说明](https://github.com/assercre/ContainerPeek/blob/compat/26.51/BUILD.md)。

This branch builds the primary **26.60** packages. To build for **26.51**, follow the [compatibility branch instructions](https://github.com/assercre/ContainerPeek/blob/compat/26.51/BUILD.md).

在 Windows x64 上使用 Python 3.11 或更新版本、Visual Studio 2022 C++ 生成工具、Clang-cl、Windows SDK 和匹配的本地实例。设置下面的环境变量，让它们分别指向客户端实例和服务端根目录。每个目录应包含 `bedrock_runtime_data` 和已安装的 LeviLamina。只编译一端时可以跳过另一端的命令。

Use Python 3.11+, Visual Studio 2022 C++ Build Tools with Clang-cl and the Windows SDK on Windows x64. Set the two environment variables to the relevant instance roots. Each root must contain `bedrock_runtime_data` and the matching LeviLamina installation. Skip the other build command if you only need one side.

```powershell
python build.py test
python build.py client "$env:BEDROCK_CLIENT"
python build.py server "$env:BEDROCK_SERVER"
```

构建脚本按 `dependencies.json` 下载并校验依赖，输出到 `.build`。构建不会安装模组。编译客户端后可以运行界面和渲染模拟测试。

The script verifies downloaded dependencies against `dependencies.json` and writes to `.build`. It does not install the mod. After building the client, run the simulated UI and rendering checks.

```powershell
python -B tests/menu_test.py
python -B tests/inventory_test.py
python -B tests/statues_test.py
python -B tests/frame_test.py
python -B tests/gauge_test.py
python -B tests/texture_test.py
python -B tests/camera_guide_test.py
```

两端构建后运行 `python package.py`。两个安装包位于 `.build/release/v1.1.1/`，脚本会打印各自的 SHA-256。重新链接时写入的时间戳可能改变文件校验值。

After both builds, run `python package.py`. The two packages appear in `.build/release/v1.1.1/`. The script prints their SHA-256 checksums. Linker timestamps can vary across builds.

## 下载校验 · Verify a download

在下载目录运行下列命令，与 [发布页](https://github.com/assercre/ContainerPeek/releases/tag/v1.1.1) 的 SHA-256 比对。
Run the command for your downloaded package and compare it with the SHA-256 on the [release page](https://github.com/assercre/ContainerPeek/releases/tag/v1.1.1).

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath 'ContainerPeek-Survival-Client-v1.1.1-MC26.60-Windows-x64.mcmod'
Get-FileHash -Algorithm SHA256 -LiteralPath 'ContainerPeek-Server-v1.1.1-MC26.60-Windows-x64.zip'
```
