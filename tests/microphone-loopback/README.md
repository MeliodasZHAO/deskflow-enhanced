# SPDX-FileCopyrightText: (C) 2026 Deskflow Enhanced contributors
# SPDX-License-Identifier: MIT

# Deskflow 麦克风恢复验证

在 Mac 上使用项目已有的 Qt 6、CMake、Python 3 和 OpenSSL 环境。执行 `bash tests/microphone-loopback/run.sh`，需约两分钟。

脚本在临时目录中编译当前工作树的麦克风会话代码。发送侧选择 Windows 的会话逻辑，替换音频采集接口。接收侧用计数器代替虚拟音频设备。监听地址限制在本机回环接口。仅替换测试身份和音频设备，协议与重试逻辑使用当前工作树源码。临时证书、私钥和数据在测试结束时删除。测试不读取日常设备的配对，也不操作正在运行的 Deskflow。

这些场景验证两进程通过 TLS 建立和恢复会话、接收侧确认、手动停止、旧会话拒绝和超时。实际 Windows 音频设备、Mac 虚拟麦克风、系统睡眠及物理键鼠需另行实测。
