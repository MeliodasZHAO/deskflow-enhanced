[下载 AU05 中文配置包](https://github.com/MeliodasZHAO/deskflow-enhanced/raw/refs/heads/main/docs/au05/AU05-Quickstart.zip)

# AU05 中文配置包

把 ZIP 解压到普通文件夹，双击 **开始配置.html**。页面可离线使用，不会安装软件、注册开机项或采集录音。先选电脑组合和输入方式，再按生成的清单操作。遇到系统或浏览器拦截快捷键，请直接在目标应用验证。

## 先试 K1，选一份预设即可

| 常用场景 | 文件 | 语音键 |
| --- | --- | --- |
| Windows 上的 Codex、ChatGPT，或已兼容这组键的接收端 | Profiles/AU05-D.ulanziDeckProfile | Ctrl + Shift + D |
| Windows 上的 Antigravity，或已兼容这组键的接收端 | Profiles/AU05-M.ulanziDeckProfile | Ctrl + M |

1. 把接收器插到 Windows 的 USB 数据口，打开 Ulanzi Studio。先在系统的声音输入中选择 AU05，确认说话时有电平。
2. 打开目标应用，点聊天输入框。用实体键盘按表中组合，确认能开始语音录入，再按一次试着结束。若手动快捷键无效，请先到应用的快捷键设置里解决。
3. 在 Ulanzi Studio 点齿轮 → 预设，右键左侧已有预设，先「导出」留底。在同一页左下角点「导入」，选一份 .ulanziDeckProfile。别导入整个社区包。出现覆盖提示就取消。
4. 选中新预设，在右侧「应用程序」绑定本机实际使用的程序。如果想随 Windows 应用自动切换，再导入另一份并分别绑定。需要 Studio 常驻时，最小化到托盘。
5. 听写后先检查文字。✓ 是回车，可能直接发送，× 是 Esc。按旋钮发送 F13，左转滚轮上，右转滚轮下。F13 在 Windows 需要 VibeSwitch 或应用自己绑定了会话搜索；未安装时可直接改为应用的搜索快捷键。

两份模板都没有绑定个人设备或程序路径。导入后请确认「听写、确认、取消、会话」四项都在。只有预设名、按键全空时，先切回原预设，用修订包重新导入。同名时请选新副本，核对后再绑定。若导入失败，请在 Studio 中新建空白预设，按表手动设置。回退时切回原来的预设后再移除新预设。

## 其他输入法

打开离线向导选微信输入法、讯飞、搜狗、Typeless、Flow、豆包、千问或其他工具。在识别端选中文并先用实体键盘测热键。再输入热键生成配置清单。Windows 侧可以为 Ctrl + Shift + 字母等组合生成实验预设，导入前请核对。系统和第三方界面可能改版，以输入法设置显示的实际触发方式为准。请勿把多个全局输入法绑到同一个键。

## 一台 Windows 控制一台 Mac

这是可选的扩展方案。单机不需要 Deskflow。两端都需要支持 MIC/2 的 Deskflow Enhanced，版本号相同不一定代表音频协议相同。先核对配对身份。Windows 作为控制端，在 Deskflow 点「共享麦克风」，Mac 点「使用 Windows 麦克风」，并把识别应用的输入设为 Deskflow Microphone。Mac 不用再安装 Ulanzi Studio。

Studio 只能跟随 Windows 前台。建议在 Mac 的 Codex 和 Antigravity 都兼容 Ctrl + Shift + D 与 Ctrl + M。若按键冲突，请优先保留原快捷键，改用单独的语音组合。Mac 的 Codex 还可用 Win + Shift + D，即 ⌘ + Shift + D。只有本次适配版的 Deskflow 有相应的输入框转换逻辑。

在 Windows 上为另一种 Mac 输入法设置热键时，Ctrl、Win、Alt 通常依次传为 Control、Command、Option。避免通过跨屏映射发送 Fn。先看接收端有没有音量，再排查文字识别。

同一对设备的两个应用持续运行时，链路意外断开会尝试恢复。主动停麦、退出 Deskflow 或电脑重启后需重新确认共享。使用前核对目标电脑。离开时请主动停止共享。

## 减少干扰与恢复

- 在 Studio 3.4.16、AU05 4.6.3 的 Windows 实机上，齿轮 → 设备中能分别关闭「自动待机」「自动关机」。前者防止空闲后掉线，后者只影响自动关机。常开更耗电，按需选择。部分文档或版本仅显示小时选项。
- 齿轮 → 通用 → 关闭「预设切换提示」。权限、安全、更新或其他程序的弹窗需要分别辨认，别一并屏蔽。
- ChatGPT 商店版更新后若只剩其他应用的预设能用，重新选中对应预设，在右侧「应用程序」重新选择更新后的 ChatGPT。不要复制别人的 WindowsApps 路径。当前用户电脑上的路径同步任务不包含在此包中。
- 新人要随登录启动，请分别检查 Studio、VibeSwitch 和 Deskflow 的登录项。导入设备预设不会改变系统启动项。
- 个人快捷键合并文件、Studio 导出原件、录音和日志只在本地保留。分享时请用原始社区 ZIP，不要把自己生成的文件打包。

## 参考

- [Ulanzi Studio 官方教程和输入法兼容表](https://docs.ulanzistudio.com/vibekey/au05/?lang=zh)
- [官方待机 FAQ，部分机型或版本与当前实机不同](https://docs.ulanzistudio.com/vibekey/faq/vibekey-faq/usage-consultation.html)
- [Windows 语音键入](https://support.microsoft.com/zh-cn/accessibility/windows/use-voice-typing-to-talk-instead-of-type-on-your-pc)
- [Mac 听写](https://support.apple.com/zh-cn/guide/mac-help/mh40584/mac)
- [Typeless 官方听写说明](https://www.typeless.com/help/quickstart/dictate)

非官方社区资料，2026-12-15。无需运行管理员命令。未附带厂商程序、固件或第三方输入法。

## 导入验证记录 · 2026-12-15

修订包给两个预设和向导生成的文件补上了 Studio 的版本标记。使用 Mac 版 Ulanzi Studio 3.5.10，通过随机生成的离线 AU05 设备记录进入预设页。分别从「导入」打开 D、M 和向导生成的 Ctrl+Shift+Y 样本，完全退出后重开。三份的听写键、回车、Esc、F13、滚轮上和滚轮下都保留，图标完整，未绑定应用。

模板面向 Windows 发送端。以上验证覆盖客户端导入和保存，未在 Windows 版 Studio 或实体 AU05 上导入修订包。Mac 直连请依照向导在本机录入快捷键。
