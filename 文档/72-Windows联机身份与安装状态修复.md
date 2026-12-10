# 联机身份恢复与便携目录兼容

## 问题与定位

用户反馈同一电脑每次打开像新安装：重复须知、重复浏览器登录、达到设备上限、安装游戏重启后不见；截图另有 `/v1/health` TLS 超时及建房页 `/v1/social/inbox` 错误。现有 ZIP 只覆盖上一轮 macOS 安装写入失败，不含这次 Windows 的失败日志，因此不能把所有用户现场都认定为已复现。

短令牌过期且网络续期失败时，客户端可能删除仍有效的长期设备授权。连接页取消会调用忘记授权的登出。社交操作成功后的收件箱或回执失败会覆盖原操作结果。HTTPS 握手原先只有 3 秒连接预算，普通请求总预算为 10 秒。游戏与普通设置按现有规则从启动器旁的文件夹读取，真实用户重启后的文件位置仍需现场核对。

## 实现与复用

- Windows 继续从 EXE 所在文件夹读取游戏和普通设置。整包移动时，现有 `portable_cache_root` 和 `GameRuntime::initialize/select_game_root/save_settings` 从新根解析相对路径。只有 macOS `/Applications` 使用第 71 号记录中的目录引导与记忆。
- 联机状态只由 `MultiplayerService` 持有：恢复/续期期间阻止重复注册；网络失败保留设备 ID、私钥和长期授权，重试继续 challenge/refresh；只有长期委托到期、撤销/失效或明确 unauthorized 清理凭据。服务结构化错误保留 code/message，避免漏判撤销。
- 连接页、好友页与旧授权页的取消改为 `logout(false)`，沿用原请求取消、代次校验和桥清理，保留已批准设备供重连。显式登出和授权撤销仍忘记凭据。授权显示按长期委托判断，超时中文提示支持重试，原始错误保留诊断。
- 原生桥只扩展 `ControlClient::social`：收件箱读取/确认失败记录延迟送达，下次刷新从原游标重试，已接受的操作保持成功；失败游标不能前进。`https_json` 连接预算改 8 秒，普通总预算仍 10 秒；证书校验、连接复用、请求已发送后禁止自动重放保持原规则。
- 游戏根选择、配置立即保存、缓存迁移继续使用 GameRuntime 原所有者，本次不增加第二份安装/磁盘状态机。主分支位于 `E:/code/.worktrees/bugg-presence-fix-main`，没有修改 Android 分支。

## 验证与范围

Windows 11 x64 / MSVC 2022 / Qt 6.8.1 构建原生启动器与 QtTest；原生 HTTPS 测试使用 MinGW Release 的真实桥库和本地 TLS 服务。

- 启动存储回归 7 项通过，包括 `/Applications` 选择、同次生效、下次恢复、取消，以及换位置或用户后直接使用便携包自身目录。
- 运行时回归 16 项通过、0 失败，涵盖设备续期成功、撤销、结构化 unauthorized、网络重试使用同一设备、长期委托到期、错误挑战、取消与迟到响应。验证游戏设置和安装记录跨重启、便携包从新路径恢复游戏和设置、包内缓存即时迁移，以及单文件桥启动和关闭。结果见 `D:/BuggBuild/presence-alpha2/mac-applications-runtime-regression.log`。
- 原生 `control_https` 7 项通过：真实 TLS 延迟 7.5 秒、握手复位重试、连接复用及授权头清除、不可信证书拒绝、发送后禁止重放，以及 inbox/ack 各失败一次后保留成功结果、原游标重试且不重复社交写入。
- 日志、截图和 UI 意图驱动位于 `D:/BuggBuild/presence-alpha2`。UI 驱动仅提供显式测试快照，加载生产 QML 页面并验证取消传 false；不伪造服务器成功结果。
- 已逐张查看 RoomsPage、FriendsPage、BuggLoginPage 在 410/960 两种宽度的超时与连接中共 12 张截图：已授权状态保留、重试为主操作、取消只在连接中出现，设置在连接中禁用，中文超时说明完整、没有低层请求路径/错误码，也没有截断或横向溢出。旧授权页沿用原顶部布局，常用房间/好友页居中，未新增布局规则。
- 构建结果见 `D:/BuggBuild/presence-alpha2/mac-applications-final-build.log`。最终程序已同步主分支工作树固定入口 `build/bugg.exe`，与构建产物 SHA-256 一致。已查看其独立整合包启动截图 `windows-portable-entry-smoke.png`，确认读取包内游戏与身份，没有新增目录提示或重复须知，日志为 `windows-portable-entry-smoke.log`。

没有部署/发布，未清理线上已累计的设备。旧设备满额需要在账号设备管理中撤销不用的授权。没有本次用户电脑日志，也没有 macOS 实机；真实游戏消失的现场路径、用户网络和打包 Mac 的 26.3 安装仍需现场验收。相关交付项保持待验证，Windows 本地通过不代替线上或 macOS 实测。
