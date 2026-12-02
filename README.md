<!-- SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors -->
<!-- SPDX-License-Identifier: MIT -->

# Deskflow Enhanced

**用一套键鼠，在 Mac 和 Windows 之间切换。** 这个独立维护的 [Deskflow](https://github.com/deskflow/deskflow) 衍生项目改进了连接流程、屏幕排列和异常恢复。提供安装预览、源码和构建说明。

[下载安装预览](https://github.com/MeliodasZHAO/deskflow-enhanced/releases) · [构建说明](#从源码构建)

**1.27.0.25 预览版已提供 Mac 和 Windows 安装包。** 本版改进首次配对引导、局域网设备发现和 Windows 显示模式恢复。退出《英雄联盟》和 WeGame 后直接切到 Mac 已通过实机验证。全新配置首次配对、双向完整输入和三台同时在线还未完成本版实机验收。 [下载 1.27.0.25 预览版](https://github.com/MeliodasZHAO/deskflow-enhanced/releases/tag/v1.27.0.25-preview)

![连接概览。两台示例电脑分别接收控制和提供键鼠](docs/screenshots/overview.png)

## 主要改进

| 场景 | 使用体验 |
| --- | --- |
| 跨平台界面 | Mac 和 Windows 共用概览、连接和屏幕排列界面。概览直接显示谁提供键鼠、谁接收控制，以及当前可以执行的操作。候选版优先使用简体中文。 |
| 首次设置与局域网发现 | Mac 上提供键鼠授权检查和指引。创建本机身份后可继续配对。连接附近电脑时保留所选网卡对应的地址及端口，也可以手动输入地址。 |
| 配对与角色切换 | 首次连接时核对对端身份。可保存可信设备。由接收端改为提供键鼠时，清除上一角色用于核对服务端的指纹。 |
| 屏幕排列 | 拖动电脑和单块显示器，设置可跨越的边缘。支持保存、撤销和查看草稿。控制端负责应用排列，接收端可查看生效结果。 |
| 加入新电脑 | 共享中确认加入设备后，运行中的核心尝试重新加载新布局。加载失败时会提示稍后重启共享。三台同时在线仍待本版实机验收。 |
| 断线与进程恢复 | 同名旧会话占用时限次重试。共享核心无响应时使用已保存的信任配置恢复连接。主动暂停后保持停止。Mac 界面强退时清理残留核心。 |
| Windows 全屏退出 | 鼠标捕获异常和显示模式变化时重新检查跨屏路线。已在退出《英雄联盟》和 WeGame 的实测中验证，Windows 鼠标可以直接切到 Mac。 |

## 界面预览

截图来自程序实际界面，使用离线示例设备。

**屏幕排列** · 拖动不同尺寸的桌面并查看共享边缘。

![两台示例电脑的排列编辑器和共享边缘](docs/screenshots/arrangement.png)

**设置** · 常用偏好、连接、日志和高级选项集中在同一窗口。

![设置窗口的简体中文界面和分类导航](docs/screenshots/settings.png)

## 从源码构建

需要支持 C++20 的编译器、CMake 3.24+、Qt 6.7+（含 SVG 和 Linguist Tools）及 OpenSSL 3.0+。按平台安装依赖后，在仓库根目录运行：

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DDESKFLOW_CANDIDATE_BUILD=ON -DBUILD_INSTALLER=OFF -DBUILD_TESTS=OFF -DUPDATE_TRANSLATIONS=OFF
cmake --build build --config Release --parallel 2
```

`DESKFLOW_CANDIDATE_BUILD` 会生成使用独立设置的 `DeskflowCandidate`。如果 CMake 找不到依赖，可设置 `CMAKE_PREFIX_PATH` 和 `OPENSSL_ROOT_DIR`，指向本机对应的安装目录。macOS 要在系统设置中授予键鼠权限。Windows 的编译器和 vcpkg 配置见[平台构建说明](docs/dev/build.md)。

## 验证与来源

早期版本已在 Windows 提供键鼠、Mac 接收控制的组合上实测移动、单击和输入，并验证 Mac 核心挂起后自动恢复、应用强退后重新打开和主动暂停。1.27.0.25 的退游戏实测观察到两端沿用同一条连接。高级逐屏排列需要两端支持对应功能并启用 TLS 与身份校验。反向物理键鼠、同时发生系统内存压力与 Windows 重启的组合场景，以及其他全屏和安全输入场景仍待覆盖。详细口径见[验证记录](docs/validation.md)。

基于 [Deskflow 上游源码](https://github.com/deskflow/deskflow/tree/c4eb0426f61e54278bf6d140411c5d218ea100e5)，感谢上游及其贡献者。保留上游版权声明、[GPL-2.0 许可证](LICENSE)、[OpenSSL 例外](LICENSES/LicenseRef-OpenSSL-Exception.txt)及各组件的[许可证](LICENSES/)。开发过程中使用了 OpenAI Codex（含 GPT‑6.1 Sol）辅助实现和测试。

## English summary

Deskflow Enhanced is an independently maintained derivative of Deskflow for sharing a keyboard and mouse between computers. It adds a common macOS and Windows connection interface, macOS permission guidance, nearby-device discovery and trust checks, per-display arrangements, layout reload when admitting a new computer, and recovery after stale sessions or an unresponsive core. Windows also rechecks display routes after display mode changes. This repository contains source code. The screenshots use offline demo devices. See [build instructions](docs/dev/build.md) and [validation notes](docs/validation.md).

Preview `1.27.0.25` provides installers for Apple silicon Macs and Windows x64. Switching from Windows to Mac after quitting League of Legends and WeGame was verified on hardware. Fresh-profile first pairing, full input in both directions, and simultaneous use of three computers are still awaiting device validation for this preview. [Download the preview](https://github.com/MeliodasZHAO/deskflow-enhanced/releases/tag/v1.27.0.25-preview).
