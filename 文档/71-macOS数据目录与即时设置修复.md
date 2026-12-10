# macOS 数据目录与即时设置修复

## 诊断

诊断包 `E:/code/bugg/error/Bugg-diagnostics-20261208-215048.zip` 显示 macOS 26.7 ARM64 安装 Minecraft 26.3 时，版本元数据无法写入下载/游戏目录。任务在文件下载前失败；启动器把 `.app/Contents/MacOS` 的父目录当作便携根，在 `/Applications` 安装时会把 `.minecraft` 与 `.buggcraft` 落到通常不可写的 `/Applications`。用户把缓存目录改到其他位置后，原缓存迁移逻辑又把“便携根外”一律判为越界；运行中的服务还可能继续持有旧缓存路径。

## 行为

- `app/startup_storage::resolve_macos_data_root` 在创建服务前解析数据根。`.app` 位于 `/Applications` 时，启动器先解释原因并要求选择目录；用户取消时不构造服务，直接退出。
- 选择器优先从实际可写的用户主目录打开，主目录不可写时再尝试用户文档、桌面。候选目录通过临时文件创建、写入及删除探测；已有 `.minecraft` 或 `.buggcraft` 不可写时同样要求用户选择。数据根不允许选回 `/Applications`。
- `/Applications` 的用户选择写入 QSettings 的 `storage/macosDataRoot`；下次启动沿用，失效或不可写时重新提示。新选择在同一次启动中成为所有游戏、配置、缓存、下载和更新服务的根。QSettings 保存失败时显示提示，本次仍立即使用所选目录。
- 普通文件夹继续使用 `.app` 所在目录，包内优先识别 `.minecraft/versions`，已有 `versions` 的目录也能直接读取。遇到 macOS App Translocation 时，启动器提示通过 Finder 把应用移至游戏所在目录再打开，避免在系统临时目录创建数据。Windows/Linux 使用可执行文件所在目录。
- `select_game_root/save_settings` 即时生效；`select_cache_root/cache_root_changed` 迁移后立即更新关联服务。macOS 中显式选中的外部缓存使用绝对路径保存，包内缓存仍保存相对路径，便于整包迁移。
- 普通便携整合包将启动器、游戏和 `.buggcraft` 一起打包；使用自定义包内缓存时同时带上 `bugg-portable.json` 和相应缓存目录。既有游戏根与缓存定位保持相对路径，整包换位置后重新解析，不依赖原电脑系统设置。macOS 的点开头目录也需要包含在压缩包中。

## 验证

- Windows 11 x64、MSVC 2022、Qt 6.8.1：构建 `runtime_test` 与 `startup_storage_test` 成功。
- `StartupStorageTest` 7 项通过，覆盖便携 `.app` 默认路径、`/Applications` 必须选目录且跨启动保存、失效/不可写选择重试、取消/缺少提示器退出，以及整合包移动后忽略旧用户目录、在新用户配置下直接使用包内路径。日志：`D:/BuggBuild/presence-alpha2/mac-applications-startup-storage.log`。
- `RuntimeTest::storage_choices_apply_immediately_and_survive_portable_relocation` 覆盖默认缓存与自定义包内缓存：当前运行选择游戏目录、修改设置，迁移缓存后即时写入新根；整个文件夹移动后新建 GameRuntime，实际识别包内游戏并恢复目录、偏好和内存设置。相关运行时回归共 16 项通过、0 失败，记录在 `mac-applications-runtime-regression.log`。
- 已查看最终 Windows 单文件 EXE 在独立临时整合包目录启动的实际截图 `windows-portable-entry-smoke.png`：正常显示包内 Portable-Proof 游戏、PortablePlayer 离线身份，没有重现须知或新增目录提示。进程工作目录在包外，配置使用包内相对游戏目录和自定义相对缓存。启动/退出码和二进制摘要见 `windows-portable-entry-smoke.log`；没有改动系统设置或原用户游戏。
- `qml_component_boundaries`、`qmllint`、`qmlformat` 和 C++ `clang-format --dry-run --Werror` 通过。启动说明和文件夹选择器已用 Windows Qt Quick 对话框打开、截图并查看：`D:/BuggBuild/presence-alpha2/mac-storage-prompt-windows.png`、`D:/BuggBuild/presence-alpha2/mac-storage-picker-windows.png`；确认继续、取消、选择器起始目录及 URL 回传流程通过。

## 验收边界

当前没有 macOS 主机或签名/公证后的 `.app` 包。本机验证覆盖通用路径策略、服务即时迁移和 Qt Quick 对话框流程，但不能证明 macOS 原生面板、文件权限、26.3 实际安装或 ARM64 包行为。应在 Mac 上分别验证 `/Applications` 首次选择与后续启动、其他位置便携默认路径、无写权限目录、取消退出，并确认 `versions/26.3/26.3.json` 成功写入；在完成前交付清单保持待验证。未执行发布或部署。
