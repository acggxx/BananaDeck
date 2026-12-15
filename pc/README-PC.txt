BananaDeck — Windows 电脑端（1.0.0）

即开即用，无需安装 Python、pip 或任何运行库：
1. 解压 BananaDeck-PC-1.0.0.zip，整个文件夹放到任意位置
2. 双击 BananaDeck-PC.bat 启动（内部运行同目录的 BananaDeck-PC.exe 独立程序；
   Python 运行环境、psutil、Pillow、WinRT 通知/OCR 组件都已打包进去）
3. 保持窗口开着即可，掌机会自动发现这台电脑
4. Windows 首次弹窗请允许 BananaDeck-PC.exe 访问“专用网络”（UDP 47820 / TCP 47821）
   Windows 11 首次运行会申请“通知访问权限”，允许后 QQ / Discord 消息才会同步到掌机上屏
   （Discord 还需在 Discord 设置 → 通知 里开启桌面通知，并关闭 Windows 专注助手 / 勿扰）
   （设置 → 隐私和安全性 → 通知 → 允许 BananaDeck-PC.exe）

关于微信消息（微信 4.x 适配）：
   新版微信不会把消息写进 Windows 通知中心，所以电脑端改为本地识别：
   - 右下角的新消息气泡（最小化 / 后台时出现）：截图 + Windows OCR 读取联系人与内容
   - 微信窗口左侧聊天列表：识别带红色未读角标的会话（需要微信窗口开着，不要最小化）
   建议：保持微信登录，尽量把微信主窗口开着以获得稳定同步；
   最小化时只能依赖新消息气泡（若气泡被系统关闭可能漏消息）。

没有开 QQ/微信/Discord，或只是想先看掌机效果：
   双击 BananaDeck-PC-demo.bat（演示模式：假遥测 + 每 7~13 秒推送一条假消息）

常用参数（可在命令行中使用，直接调用 exe）：
   BananaDeck-PC.exe                 正常运行
   BananaDeck-PC.exe --demo          演示模式
   BananaDeck-PC.exe --token 1234    配对码（需与掌机 /data/BananaDeck/token.txt 一致）
   BananaDeck-PC.exe --all           镜像所有应用的通知，不只 QQ/微信/Discord
   BANANADECK_LANG=en BananaDeck-PC.exe  强制英文控制台（默认跟随 Windows 显示语言）
   BananaDeck-PC.exe --once          打印一次遥测 JSON 后退出

文件说明：
   BananaDeck-PC.exe      独立可执行程序（约 30 MB，单文件，无外部依赖；已内置 CPU 温度库）
   BananaDeck-PC.bat      双击启动（优先调用 exe）
   BananaDeck-PC-demo.bat 双击启动演示模式
   bananadeck_pc.py       源码（仅开发/排障用；运行需要 Python 3.9+ 与 requirements.txt）
   requirements.txt       源码模式依赖清单（exe 模式不需要）
   lhm/                   源码模式的 CPU 温度库（exe 已内置，用 exe 时无需理会）

CPU 温度（掌机概览页 CPU 卡片上的温度）：
   Windows 没有统一的温度接口，电脑端通过内置的 LibreHardwareMonitorLib 读取 CPU 封装
   温度，需要机器上有 PawnIO 驱动（LibreHardwareMonitor 0.9.5+ 的要求）：
       管理员终端执行  winget install namazso.PawnIO
   安装后重新打开 BananaDeck-PC.exe（部分机器还需“以管理员身份运行”）。
   没装驱动时掌机 CPU 温度显示 --°C，占用率/频率等其余指标照常工作。

运行环境：Windows 10 / 11，与掌机连接同一个 Wi-Fi / 局域网。


------------------------------------------------------------
English quick start
------------------------------------------------------------
Unzip and double-click BananaDeck-PC.bat (a self-contained exe, no Python/pip needed;
use BananaDeck-PC-demo.bat to preview with fake telemetry and QQ/WeChat/Discord messages).
On first run allow Private network access and Windows notification access
(Settings > System > Notifications > allow BananaDeck-PC.exe). QQ and Discord use
Windows toast mirroring — in Discord also enable desktop notifications in its own
settings and keep Focus Assist / Do Not Disturb off. WeChat 4.x does not post Windows
toasts; the agent reads its popup bubbles and chat list instead, so keep WeChat open.
CPU temperature uses the bundled LibreHardwareMonitorLib and needs the PawnIO driver
(elevated terminal: winget install namazso.PawnIO), otherwise it shows --°C.
The console/help text follows the Windows display language; set BANANADECK_LANG=en|zh
to override it. The handheld UI language is automatic too (Chinese / English).
