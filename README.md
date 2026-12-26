<!-- SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors -->
<!-- SPDX-License-Identifier: MIT -->

# Deskflow Enhanced

**用一套键鼠，在 Mac 和 Windows 之间切换。** 这个独立维护的 [Deskflow](https://github.com/deskflow/deskflow) 衍生项目改进了连接流程、屏幕排列和异常恢复。提供安装预览、源码和构建说明。

[下载安装预览](https://github.com/MeliodasZHAO/deskflow-enhanced/releases) · [构建说明](#从源码构建)

**1.27.0.25 预览版已提供 Mac 和 Windows 安装包。** 本版改进首次配对引导、局域网设备发现和 Windows 显示模式恢复。退出《英雄联盟》和 WeGame 后直接切到 Mac 已通过实机验证。全新配置首次配对、双向完整输入和三台同时在线还未完成本版实机验收。 [下载 1.27.0.25 预览版](https://github.com/MeliodasZHAO/deskflow-enhanced/releases/tag/v1.27.0.25-preview)

**源码新增 Windows → Mac 麦克风共享。** 两端需运行支持 MIC/2 的候选版，已发布的 1.27.0.25 安装包不含此功能。使用 AU05 的朋友可单独下载[中文配置包](https://github.com/MeliodasZHAO/deskflow-enhanced/raw/refs/heads/main/docs/au05/AU05-Quickstart.zip)，解压后打开 `开始配置.html`。可在 Windows 单机使用，也可配合跨屏输入。[配置说明与导入记录](docs/au05/README.md)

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

## 让 Mac 使用 Windows 麦克风

1. 在 Windows 里选好默认麦克风。先让 Windows 提供键鼠、Mac 接收控制，完成配对并保留 TLS 和对端身份核验。
2. Windows 点击「共享麦克风」。连接了多台电脑时，选中目标 Mac。
3. 首次使用时，Mac 点击「设置共享麦克风」安装随应用提供的虚拟音频驱动。安装需系统授权，并会短暂重启系统音频服务。安装后点击「使用 Windows 麦克风」。如果邀请已超时，请在 Windows 再次发起。
4. 在 Mac 的听写或录音应用里选择 Deskflow Microphone。接收时会尝试切换默认输入，停止时若默认输入仍是该设备，会尝试恢复此前的选择。

音频使用独立连接，默认使用 TCP 34801。双方首次同意并建立共享后，短时断线可恢复到同一台已配对电脑。离线时暂停采集，重新上线后限时重试。任一端可以停止共享或取消重连。默认情况下，退出应用或重启电脑后需要双方再次开启。Mac 可以先点接收，最多等待 90 秒。

可选的[指定电脑跨重启恢复](tests/microphone-loopback/README.md)需要双方分别启用并成功共享一次。仅当身份和上一次共享记录都匹配时才会恢复。主动停止共享或取消重连会撤销这一轮恢复。

Mac 接收端在识别到 Codex 聊天输入框时，可把远端 Ctrl+Shift+D 或 Ctrl+M 转为 ⇧⌘D。Antigravity 会话搜索结果可用旋钮逐项选择。识别不到目标时保留原输入。带修饰键的滚动和普通页面滚动不做转换。

## 从源码构建

需要支持 C++20 的编译器、CMake 3.24+、Qt 6.7+（含 SVG 和 Linguist Tools）及 OpenSSL 3.0+。按平台安装依赖后，在仓库根目录运行：

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DDESKFLOW_CANDIDATE_BUILD=ON -DBUILD_INSTALLER=OFF -DBUILD_TESTS=OFF -DUPDATE_TRANSLATIONS=OFF
cmake --build build --config Release --parallel 2
```

`DESKFLOW_CANDIDATE_BUILD` 会生成使用独立设置的 `DeskflowCandidate`。如果 CMake 找不到依赖，可设置 `CMAKE_PREFIX_PATH` 和 `OPENSSL_ROOT_DIR`，指向本机对应的安装目录。macOS 要在系统设置中授予键鼠权限。Windows 的编译器和 vcpkg 配置见[平台构建说明](docs/dev/build.md)。

Mac 候选版构建时会拉取固定提交的 [libASPL](https://github.com/gavv/libASPL)，并将虚拟麦克风安装程序嵌入应用。仅安装键鼠共享时无需运行音频驱动安装程序。

## 验证与来源

早期版本已在 Windows 提供键鼠、Mac 接收控制的组合上实测移动、单击和输入，并验证 Mac 核心挂起后自动恢复、应用强退后重新打开和主动暂停。1.27.0.25 的退游戏实测观察到两端沿用同一条连接。高级逐屏排列需要两端支持对应功能并启用 TLS 与身份校验。反向物理键鼠、同时发生系统内存压力与 Windows 重启的组合场景，以及其他全屏和安全输入场景仍待覆盖。详细口径见[验证记录](docs/validation.md)。

基于 [Deskflow 上游源码](https://github.com/deskflow/deskflow/tree/c4eb0426f61e54278bf6d140411c5d218ea100e5)，感谢上游及其贡献者。保留上游版权声明、[GPL-2.0 许可证](LICENSE)、[OpenSSL 例外](LICENSES/LicenseRef-OpenSSL-Exception.txt)及各组件的[许可证](LICENSES/)。开发过程中使用了 OpenAI Codex（含 GPT‑6.1 Sol）辅助实现和测试。

## English summary

Deskflow Enhanced is an independently maintained derivative of Deskflow for sharing a keyboard and mouse between computers. It adds a common macOS and Windows connection interface, macOS permission guidance, nearby-device discovery and trust checks, per-display arrangements, layout reload when admitting a new computer, and recovery after stale sessions or an unresponsive core. Windows also rechecks display routes after display mode changes. This repository contains source code. The screenshots use offline demo devices. See [build instructions](docs/dev/build.md) and [validation notes](docs/validation.md).

The source branch adds opt-in Windows-to-Mac microphone sharing. Both peers need MIC/2. The 1.27.0.25 download predates this feature. An optional [AU05 setup kit](docs/au05/) includes two Windows presets and an offline guide in Chinese.

Preview `1.27.0.25` provides installers for Apple silicon Macs and Windows x64. Switching from Windows to Mac after quitting League of Legends and WeGame was verified on hardware. Fresh-profile first pairing, full input in both directions, and simultaneous use of three computers are still awaiting device validation for this preview. [Download the preview](https://github.com/MeliodasZHAO/deskflow-enhanced/releases/tag/v1.27.0.25-preview).
