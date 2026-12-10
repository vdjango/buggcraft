#include "app/startup_storage.h"

#include <QDir>
#include <QFileInfo>
#include <QSettings>
#include <QStandardPaths>
#include <QTemporaryFile>

namespace bugg {
namespace {
QString normalized_directory(const QString& path) {
  const QFileInfo info(path);
  const auto canonical = info.canonicalFilePath();
  return QDir::cleanPath(canonical.isEmpty() ? info.absoluteFilePath() : canonical);
}

bool applications_directory(const QString& path) {
  for (const auto& root :
       {QStringLiteral("/Applications"), QStringLiteral("/System/Volumes/Data/Applications")})
    if (path.compare(root, Qt::CaseInsensitive) == 0 ||
        path.startsWith(root + '/', Qt::CaseInsensitive))
      return true;
  return false;
}

bool directory_writable(const QString& path) {
  const QFileInfo info(path);
  if (path.isEmpty() || !info.exists() || !info.isDir()) return false;
  QTemporaryFile probe(QDir(path).filePath(".bugg-write-check-XXXXXX"));
  if (!probe.open() || probe.write("Bugg", 4) != 4 || !probe.flush()) return false;
  probe.close();
  return probe.remove();
}

bool data_root_writable(const QString& path) {
  if (!directory_writable(path)) return false;
  for (const auto& name : {".minecraft", ".buggcraft"}) {
    const auto child = QDir(path).filePath(name);
    const QFileInfo child_info(child);
    if ((child_info.exists() || child_info.isSymLink()) && !directory_writable(child)) return false;
  }
  return true;
}
}  // namespace

QString resolve_macos_data_root(const QString& application_directory, QSettings& settings,
                                const StoragePrompt& prompt) {
  auto launcher_directory = QDir::cleanPath(application_directory);
  if (launcher_directory.endsWith(".app/Contents/MacOS", Qt::CaseInsensitive))
    launcher_directory = QDir::cleanPath(launcher_directory + "/../../..");
  if (launcher_directory.startsWith("/private/var/folders/") &&
      launcher_directory.contains("/AppTranslocation/") && launcher_directory.endsWith("/d")) {
    if (prompt)
      prompt({},
             "macOS 正在从临时位置运行 Bugg，无法读取启动器旁的游戏和设置。"
             "请退出后，在 Finder 中把 Bugg.app 拖到游戏所在文件夹，再打开。",
             false);
    return {};
  }
  const auto normalized = normalized_directory(launcher_directory);
  if (!applications_directory(launcher_directory) && !applications_directory(normalized))
    return launcher_directory;

  const auto saved_directory = settings.value("storage/macosDataRoot").toString();
  if (!saved_directory.isEmpty()) {
    const auto saved = normalized_directory(saved_directory);
    if (!applications_directory(saved) && data_root_writable(saved)) return saved;
  }
  if (!prompt) return {};

  const QStringList picker_locations{
      QStandardPaths::writableLocation(QStandardPaths::HomeLocation),
      QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
      QStandardPaths::writableLocation(QStandardPaths::DesktopLocation)};
  QString initial_directory = QDir::homePath();
  for (const auto& location : picker_locations) {
    if (directory_writable(location)) {
      initial_directory = normalized_directory(location);
      break;
    }
  }

  QString explanation =
      "启动器位于 "
      "/Applications，该位置通常不允许写入游戏和启动器数据。请选择一个你有写入权限的文件夹；"
      "已有 Bugg "
      "数据时，请选择原来的数据文件夹。选择器优先打开可写的用户主目录。取消将退出启动器。";
  if (!saved_directory.isEmpty()) explanation += "之前选择的文件夹已失效或不可写，请重新选择。";

  while (true) {
    const auto selected = prompt(initial_directory, explanation, true);
    if (!selected || selected->isEmpty()) return {};
    const auto directory = normalized_directory(*selected);
    if (applications_directory(*selected) || applications_directory(directory)) {
      explanation = "数据目录不能位于 /Applications，请选择其他文件夹。取消将退出启动器。";
      continue;
    }
    if (!data_root_writable(directory)) {
      explanation =
          "所选文件夹无法写入，请重新选择有写入权限的文件夹。游戏、下载、设置和缓存都会保存在这里。"
          "取消将退出启动器。";
      continue;
    }

    settings.setValue("storage/macosDataRoot", directory);
    settings.sync();
    if (settings.status() != QSettings::NoError)
      prompt(initial_directory,
             "本次启动会立即使用所选文件夹，但启动器无法记住该选择；下次启动时需要重新选择。",
             false);
    return directory;
  }
}

}  // namespace bugg
