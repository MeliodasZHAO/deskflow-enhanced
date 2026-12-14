<!-- SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors -->
<!-- SPDX-License-Identifier: MIT -->

# 验证记录 · Validation

此版本以 Deskflow 上游 `c4eb0426f61e54278bf6d140411c5d218ea100e5` 为基线。2026 年 11 月的修改涉及连接界面、首次设置、配对、屏幕排列和共享核心的恢复。上游代码、构建说明及许可证随源码保留，公开历史从这一源码快照开始。

## 麦克风恢复与 AU05 · 2026-12-15

使用已配对的 Windows 和 Apple 芯片 Mac，双方运行 MIC/2 版本。通过暂时挂起 Mac 上的对应进程触发超时。恢复期间没有手动点击共享。

| 场景 | 本次观测 |
| --- | --- |
| 仅音频中断 | 音频在 2.87 秒后重连，键鼠连接未变。 |
| 键鼠和音频一起中断 | 键鼠恢复后 0.818 秒，音频自动恢复。 |
| Mac 主动停止 | Windows 恢复共享入口，16 秒后仍未监听。 |
| Windows 主动停止 | Mac 恢复使用入口，16 秒内未自动接入。 |

上述时间是单次实测值。音频传输恢复与语音识别准确率分开验证。可在 Mac 运行[本机回环测试](../tests/microphone-loopback/)复核证书拒绝、断线、恢复、停止与超时。测试使用临时证书和模拟音频，不访问日用配置。

[AU05 配置包](au05/)已通过 Mac 版 Ulanzi Studio 3.5.10 的独立离线导入和重开测试。未在日用实体设备上覆盖或导入模板。

## 1.27.0.25 预览版

- Apple 芯片 Mac 与 Windows x64 的发布包均通过原生构建、安装启动和包内容检查。 [构建记录](https://github.com/MeliodasZHAO/deskflow-enhanced/actions/runs/46474733746)
- 在实体 Windows 与实体 Mac 上，退出《英雄联盟》和 WeGame 后，Windows 鼠标可从原切屏边缘直接移入 Mac。监控记录显示退出前后为同一条 TCP 连接，两端核心均未重启。
- 本版未完成全新配置首次配对、双向移动与单击和输入，以及加入第三台 UTM 后保持原连接的实机验收。 [预览版发行说明](https://github.com/MeliodasZHAO/deskflow-enhanced/releases/tag/v1.27.0.25-preview)

## 早期版本的真机验证

| 验证项 | 结果 |
| --- | --- |
| Windows 键鼠 → Mac | 用户使用实际设备确认鼠标移动、单击、文本输入通过。 |
| Mac 核心仍在但失去响应 | 暂停共享子进程模拟卡死，约 19 秒内替换核心，自动恢复与 Windows 的连接和生效排列。 |
| 强制结束 Mac 界面进程 | 核心随界面退出。通过正常入口重新打开后，重新连接并恢复屏幕排列。 |
| 主动断开 | 观察约 26 秒，核心保持停止。手动连接后正常恢复。 |

以上早期测试的实际使用方向为 Windows → Mac。反向物理输入、真实 Windows 重启与 Mac 内存压力同时发生的组合，以及系统安全输入场景尚待验证。系统内存压力的具体原因未确认。Linux 仍可使用手动连接，局域网自动发现的能力因平台而异。

## 自动测试和截图

- 已从公开快照重新构建 macOS 候选版界面、共享核心和中文资源。
- macOS 最终修订通过连接流程、共享核心生命周期、本地 IPC、客户端重试、身份校验、自动恢复和父进程退出 7 组相关回归测试。
- Windows 与 Linux 的普通构建测试来自两个最终恢复补丁之前的同一主体代码。Windows 实机使用兼容的控制端构建完成上述键鼠检查。
- README 截图由此源码的 Qt 界面生成，使用示例设备和独立配置。屏幕排列图展示兼容的整台电脑排列。

## 在本机运行测试

常规源码测试：

```sh
cmake -S . -B build-tests -DBUILD_TESTS=ON -DSKIP_BUILD_TESTS=ON -DBUILD_INSTALLER=OFF -DUPDATE_TRANSLATIONS=OFF
cmake --build build-tests --config Release --parallel 2
ctest --test-dir build-tests/src/unittests -C Release --output-on-failure
```

离线界面和连接流程测试：

```sh
cmake -S . -B build-lab -DDESKFLOW_LAB_BUILD=ON -DDESKFLOW_UI_REVIEW_BUILD=ON -DBUILD_TESTS=OFF -DBUILD_INSTALLER=OFF -DUPDATE_TRANSLATIONS=OFF
cmake --build build-lab --config Release --parallel 2
ctest --test-dir build-lab -C Release --output-on-failure
```

The final recovery changes were tested on macOS with a Windows controller. Simulated core suspension, abrupt GUI exit, and deliberate pause were exercised on the installed Mac build. Physical input was verified from Windows to Mac. The README uses offline application screenshots with demo devices.
