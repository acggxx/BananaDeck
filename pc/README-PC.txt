BananaDeck — Windows 电脑端（1.0.3）

即开即用，无需安装 Python、pip 或任何运行库：
1. 解压 BananaDeck-PC-1.0.3.zip，整个文件夹放到任意位置
2. 双击 BananaDeck-PC.bat 启动（内部运行同目录的 BananaDeck-PC.exe 独立程序；
   Python 运行环境、psutil、WinRT 通知组件都已打包进去）
3. 保持窗口开着即可，掌机会自动发现这台电脑
4. Windows 首次弹窗请允许 BananaDeck-PC.exe 访问"专用网络"（UDP 47820 / TCP 47821）
   Windows 11 首次运行会申请"通知访问权限"，允许后 QQ / Discord 消息才会同步到掌机上屏
   （Discord 还需在 Discord 设置 → 通知 里开启桌面通知，并关闭 Windows 专注助手 / 勿扰）
   （设置 → 隐私和安全性 → 通知 → 允许 BananaDeck-PC.exe）

消息镜像仅支持 QQ / Discord（Windows 系统通知）；不再支持微信消息。

1.0.3 三方兼容（电脑 exe > CFM > BFM）：
- 只要开着本电脑端 exe，掌机 BananaDeck 永远优先连电脑 exe（完整电脑监控与 QQ/Discord 通知）。
- 不开本 exe 时，掌机端会自动连本机 CFM 或 BFM 内嵌服务（复用 8081 / 8080 端口）；
  此时打开 CFM 或 BFM 网页顶栏的「🖥 BananaDeck」面板，即可给掌机上屏推送消息、切主题。
- 本 exe 中途打开后，掌机会在约 2 秒内自动从 CFM/BFM 切回电脑数据，无需重启任何程序。
- 新增对网页通知转发命令 push_notify 的支持（需 1.0.3 版 exe；旧版 exe 只是收不到网页转发通知）。
- 未运行本 exe 时，掌机连 CFM/BFM 内嵌服务会显示掌机本机数据；运行本 exe 后几秒内自动优先切回电脑数据。

没有开 QQ/Discord，或只是想先看掌机效果：
   双击 BananaDeck-PC-demo.bat（演示模式：假遥测 + 每 7~13 秒推送一条假消息）

常用参数（可在命令行中使用，直接调用 exe）：
   BananaDeck-PC.exe                 正常运行
   BananaDeck-PC.exe --demo          演示模式
   BananaDeck-PC.exe --token 1234    配对码（需与掌机 /data/BananaDeck/token.txt 一致）
   BananaDeck-PC.exe --all           镜像所有应用的通知，不只 QQ/Discord
   BANANADECK_LANG=en BananaDeck-PC.exe  强制英文控制台（默认跟随 Windows 显示语言）
   BananaDeck-PC.exe --once          打印一次遥测 JSON 后退出

文件说明：
   BananaDeck-PC.exe      独立可执行程序（单文件，无外部依赖；已内置 CPU 温度库）
   BananaDeck-PC.bat      双击启动（优先调用 exe）
   BananaDeck-PC-demo.bat 双击启动演示模式
   bananadeck_pc.py       源码（仅开发/排障用；运行需要 Python 3.9+ 与 requirements.txt）
   requirements.txt       源码模式依赖清单（exe 模式不需要）
   lhm/                   源码模式的 CPU 温度库（exe 已内置，用 exe 时无需理会）

CPU 温度（掌机概览页 CPU 卡片上的温度）：
   Windows 没有统一的温度接口，电脑端通过内置的 LibreHardwareMonitorLib 读取 CPU 封装
   温度，需要机器上有 PawnIO 驱动（LibreHardwareMonitor 0.9.5+ 的要求）：
       管理员终端执行  winget install namazso.PawnIO
   安装后重新打开 BananaDeck-PC.exe（部分机器还需"以管理员身份运行"）。
   没装驱动时掌机 CPU 温度显示 --°C，占用率/频率等其余指标照常工作。

运行环境：Windows 10 / 11，与掌机连接同一个 Wi-Fi / 局域网。


------------------------------------------------------------
English quick start
------------------------------------------------------------
Unzip and double-click BananaDeck-PC.bat (a self-contained exe, no Python/pip needed;
use BananaDeck-PC-demo.bat to preview with fake telemetry and QQ/Discord messages).
On first run allow Private network access and Windows notification access
(Settings > System > Notifications > allow BananaDeck-PC.exe). QQ and Discord use
Windows toast mirroring — in Discord also enable desktop notifications in its own
settings and keep Focus Assist / Do Not Disturb off. WeChat mirroring is not supported.
CPU temperature uses the bundled LibreHardwareMonitorLib and needs the PawnIO driver
(elevated terminal: winget install namazso.PawnIO), otherwise it shows --°C.
The console/help text follows the Windows display language; set BANANADECK_LANG=en|zh
to override it. The handheld UI language is automatic too (Chinese / English).
