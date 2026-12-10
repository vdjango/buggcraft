# macOS 数据目录与即时设置修复

## 诊断

用户报告 macOS 安装 Minecraft 26.3 时提示版本元数据无法写入下载目录，修改缓存位置时提示资源路径越界。提供的 `E:/code/bugg/error/Bugg-diagnostics-20261209-002955.zip` 与 `Bugg-diagnostics-20261209-002955-1.zip` 内容相同，日志记录了资源路径越界。代码检查发现启动器把 `.app/Contents/MacOS` 的父目录当作便携根，在 `/Applications` 安装时会把 `.minecraft` 与 `.buggcraft` 落到通常不可写的 `/Applications`。原缓存迁移逻辑把便携根外的路径判为越界，运行中的服务还可能继续持有旧缓存路径。

启动器默认编译仓库内的依赖核心快照，保证开发机和 CI 对同一整合包使用相同的解析代码。源站共享 C++ 解析器已同步同一修改并完成本地测试。Mac 测试包按固定提交编译原生桥，保证 TLS 和社交收件箱修复进入打包产物。

## 行为

- `app/startup_storage::resolve_macos_data_root` 在创建服务前解析数据根。`.app` 位于 `/Applications` 时，启动器先解释原因并要求选择目录；用户取消时不构造服务，直接退出。
- 选择器优先从实际可写的用户主目录打开，主目录不可写时再尝试用户文档、桌面。候选目录通过临时文件创建、写入及删除探测；已有 `.minecraft` 或 `.buggcraft` 不可写时同样要求用户选择。数据根不允许选回 `/Applications`。
- `/Applications` 的用户选择写入 QSettings 的 `storage/macosDataRoot`；下次启动沿用，失效或不可写时重新提示。新选择在同一次启动中成为所有游戏、配置、缓存、下载和更新服务的根。QSettings 保存失败时显示提示，本次仍立即使用所选目录。
- 普通文件夹继续使用 `.app` 所在目录，包内优先识别 `.minecraft/versions`，已有 `versions` 的目录也能直接读取。遇到 macOS App Translocation 时，启动器提示通过 Finder 把应用移至游戏所在目录再打开，避免在系统临时目录创建数据。Windows/Linux 使用可执行文件所在目录。
- `select_game_root/save_settings` 即时生效；`select_cache_root/cache_root_changed` 迁移后立即更新关联服务。macOS 中显式选中的外部缓存使用绝对路径保存，包内缓存仍保存相对路径，便于整包迁移。
- 依赖核心处理缺少 mod ID 所属者的 Forge `dependencies` 数组时保留包内模组记录并报告未归属声明。Fabric 描述中的合法原始换行在严格 JSON 解析前转义，不丢失文本。逐 JAR 解析失败由启动器现有错误收集路径记录，继续读取包内其他 JAR；解析缓存升到 `native-1.4.2`，旧格式缓存会按原流程重解析。
- 普通便携整合包将启动器、游戏和 `.buggcraft` 一起打包；使用自定义包内缓存时同时带上 `bugg-portable.json` 和相应缓存目录。既有游戏根与缓存定位保持相对路径，整包换位置后重新解析，不依赖原电脑系统设置。macOS 的点开头目录也需要包含在压缩包中。

## 验证

- Windows 11 x64、MSVC 2022、Qt 6.8.1：构建 `runtime_test` 与 `startup_storage_test` 成功。
- `StartupStorageTest` 7 项通过，覆盖便携 `.app` 默认路径、`/Applications` 必须选目录且跨启动保存、失效/不可写选择重试、取消/缺少提示器退出，以及整合包移动后忽略旧用户目录、在新用户配置下直接使用包内路径。日志：`D:/BuggBuild/presence-alpha2/mac-applications-startup-storage.log`。
- `RuntimeTest::storage_choices_apply_immediately_and_survive_portable_relocation` 覆盖默认缓存与自定义包内缓存：当前运行选择游戏目录、修改设置，迁移缓存后即时写入新根；整个文件夹移动后新建 GameRuntime，实际识别包内游戏并恢复目录、偏好和内存设置。相关运行时回归共 16 项通过、0 失败，记录在 `mac-applications-runtime-regression.log`。
- 已查看最终 Windows 单文件 EXE 在独立临时整合包目录启动的实际截图 `windows-portable-entry-smoke.png`：正常显示包内 Portable-Proof 游戏、PortablePlayer 离线身份，没有重现须知或新增目录提示。进程工作目录在包外，配置使用包内相对游戏目录和自定义相对缓存。启动/退出码和二进制摘要见 `windows-portable-entry-smoke.log`；没有改动系统设置或原用户游戏。
- `qml_component_boundaries`、`qmllint`、`qmlformat` 和 C++ `clang-format --dry-run --Werror` 通过。启动说明和文件夹选择器已用 Windows Qt Quick 对话框打开、截图并查看：`D:/BuggBuild/presence-alpha2/mac-storage-prompt-windows.png`、`D:/BuggBuild/presence-alpha2/mac-storage-picker-windows.png`；确认继续、取消、选择器起始目录及 URL 回传流程通过。

- Windows 真实整合包回归中，Cisco's Fantasy Medieval RPG [Ultimate] 在修复前能复现原 JSON 数组异常，修复后通过 301 个文件的导入。EVON'S BETTER CRAFT 通过导入、校验和 Java 25 启动准备。测试结束于游戏启动前。
- Windows 11 x64 通过版本选择、元数据容错、登录设备续登和便携目录搬迁回归。
- [最终 Mac 双架构 alpha.3 构建](https://github.com/vdjango/buggcraft/actions/runs/48471981519) 通过目录和模组格式回归、原生桥 TLS 回归、签名检查和 ZIP 解压后启动检查。启动器源码为 `cd09e3e`，包内原生桥源码为 `1c7d9de`。
- `control_https` 的 7 项真实 TLS 回环测试在 Windows 及 Mac 双架构通过，包括慢握手、连接恢复和 inbox/ack 暂时失败后的原游标重试。原生桥修复在临时分支 `test/launcher-alpha3-bridge-20261210`，HEAD `8dee22d`，尚未进入主分支。

## 验收边界

本机没有 macOS 测试设备。用户将手动验收最终 Mac 构建包，重点覆盖 `/Applications` 数据目录选择与下次启动记忆、其他位置便携默认路径、Minecraft 26.3 元数据写入、切换缓存立即生效和整合包导入。Mac 实际文件权限、Finder 启动与资源安装仍待用户回报。没有创建发布或部署。

## 2026-12-10 新诊断包复查

`Bugg-diagnostics-20261210-115352(2).zip` 标记启动器版本 `2.0.4-alpha.2`。Prominence™ II: Hasturian Era 连续三次因“资源包含不安全路径”失败。取回日志中同一发布的 ZIP 后，归档和 598 项清单检查通过。联机日志记录到原设备的续期请求返回 HTTP 200。

alpha.5 在现有启动目录选择中识别 `/System/Volumes/Data/Applications`，测试覆盖选择后即时使用与重启读取。Forge 和 NeoForge 的可选 features 元数据形状异常时保留模组及其他依赖声明，本地事实缓存升为 `native-1.4.3`。Fabric 别名重叠记录为待核验，由加载器选取提供者。实际下载中发现备用 CDN 返回 404 时主 CDN 仍可提供同一 JAR，下载流程在原重试预算内回查暂时跳过的候选地址。完整导入及真机验收分别记录。
