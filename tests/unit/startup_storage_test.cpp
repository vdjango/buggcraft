#include "app/startup_storage.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QTemporaryDir>
#include <QtTest>

using namespace bugg;

class StartupStorageTest : public QObject {
  Q_OBJECT
 private slots:
  void portable_bundle_uses_its_containing_folder() {
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const auto executable_directory = root.filePath("Bugg.app/Contents/MacOS");
    QVERIFY(QDir().mkpath(executable_directory));
    QSettings settings(root.filePath("bootstrap.ini"), QSettings::IniFormat);
    settings.setValue("storage/macosDataRoot", root.filePath("old-choice"));
    int prompts = 0;
    const auto selected = resolve_macos_data_root(
        executable_directory, settings,
        [&](const QString&, const QString&, bool) -> std::optional<QString> {
          ++prompts;
          return std::nullopt;
        });
    QCOMPARE(selected, QDir::cleanPath(root.path()));
    QCOMPARE(prompts, 0);
    QVERIFY(
        QDir(root.path()).entryList({".bugg-write-check-*"}, QDir::Files | QDir::Hidden).isEmpty());
  }

  void applications_requires_selection_and_returns_it_immediately() {
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const auto destination = root.filePath("Bugg 游戏数据");
    QVERIFY(QDir().mkpath(destination));
    const auto canonical = QFileInfo(destination).canonicalFilePath();
    QSettings settings(root.filePath("bootstrap.ini"), QSettings::IniFormat);
    int prompts = 0;
    QString initial_directory;
    QString explanation;
    bool requested_directory = false;
    const auto selected =
        resolve_macos_data_root("/Applications/Bugg.app/Contents/MacOS", settings,
                                [&](const QString& initial, const QString& message,
                                    bool request) -> std::optional<QString> {
                                  ++prompts;
                                  initial_directory = initial;
                                  explanation = message;
                                  requested_directory = request;
                                  return destination;
                                });
    QCOMPARE(prompts, 1);
    QVERIFY(requested_directory);
    QVERIFY(explanation.contains("/Applications"));
    QCOMPARE(initial_directory, QFileInfo(QDir::homePath()).canonicalFilePath());
    QCOMPARE(selected, canonical);
    QCOMPARE(settings.value("storage/macosDataRoot").toString(), canonical);

    QSettings restored(root.filePath("bootstrap.ini"), QSettings::IniFormat);
    const auto reused = resolve_macos_data_root(
        "/Applications/Tools/Bugg.app/Contents/MacOS", restored,
        [&](const QString&, const QString&, bool) -> std::optional<QString> {
          ++prompts;
          return std::nullopt;
        });
    QCOMPARE(reused, canonical);
    QCOMPARE(prompts, 1);
  }

  void applications_fail_closed_without_a_prompt() {
    QTemporaryDir root;
    QVERIFY(root.isValid());
    QSettings settings(root.filePath("bootstrap.ini"), QSettings::IniFormat);
    QCOMPARE(resolve_macos_data_root("/Applications/Bugg.app/Contents/MacOS", settings, {}),
             QString());
  }

  void applications_firmlink_requires_and_remembers_selection() {
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const auto destination = root.filePath("Minecraft 数据");
    QVERIFY(QDir().mkpath(destination));
    const auto application_directory =
        QStringLiteral("/System/Volumes/Data/Applications/Bugg.app/Contents/MacOS");
    QSettings settings(root.filePath("bootstrap.ini"), QSettings::IniFormat);
    int prompts = 0;
    bool requested_directory = false;
    QString explanation;
    const auto selected =
        resolve_macos_data_root(application_directory, settings,
                                [&](const QString&, const QString& message,
                                    bool request_directory) -> std::optional<QString> {
                                  ++prompts;
                                  requested_directory = request_directory;
                                  explanation = message;
                                  return destination;
                                });
    QCOMPARE(selected, QFileInfo(destination).canonicalFilePath());
    QCOMPARE(prompts, 1);
    QVERIFY(requested_directory);
    QVERIFY(explanation.contains("/Applications"));

    QSettings restored(root.filePath("bootstrap.ini"), QSettings::IniFormat);
    const auto reused = resolve_macos_data_root(
        application_directory, restored,
        [&](const QString&, const QString&, bool) -> std::optional<QString> {
          ++prompts;
          return std::nullopt;
        });
    QCOMPARE(reused, selected);
    QCOMPARE(prompts, 1);
  }

  void translocated_bundle_explains_how_to_open_its_real_folder() {
    QTemporaryDir root;
    QVERIFY(root.isValid());
    QSettings settings(root.filePath("bootstrap.ini"), QSettings::IniFormat);
    QString message;
    bool opens_picker = true;
    const auto selected = resolve_macos_data_root(
        "/private/var/folders/ab/cd/T/AppTranslocation/uuid/d/Bugg.app/Contents/MacOS", settings,
        [&](const QString&, const QString& explanation, bool request_directory) {
          message = explanation;
          opens_picker = request_directory;
          return std::nullopt;
        });
    QVERIFY(selected.isEmpty());
    QVERIFY(message.contains("Finder"));
    QVERIFY(!opens_picker);
    QVERIFY(settings.allKeys().isEmpty());
  }

  void invalid_choices_reprompt_and_cancel_never_uses_applications() {
    QTemporaryDir root;
    QVERIFY(root.isValid());
    QSettings settings(root.filePath("bootstrap.ini"), QSettings::IniFormat);
    settings.setValue("storage/macosDataRoot", root.filePath("missing-old-choice"));
    int prompts = 0;
    QStringList explanations;
    const auto selected = resolve_macos_data_root(
        "/Applications/Bugg.app/Contents/MacOS", settings,
        [&](const QString&, const QString& message, bool) -> std::optional<QString> {
          explanations.append(message);
          if (++prompts == 1) return QStringLiteral("/Applications");
          if (prompts == 2) return root.filePath("missing");
          return QString{};
        });
    QVERIFY(selected.isEmpty());
    QCOMPARE(prompts, 3);
    QVERIFY(explanations[0].contains("之前选择"));
    QVERIFY(explanations[1].contains("不能位于 /Applications"));
    QVERIFY(explanations[2].contains("无法写入"));
    QCOMPARE(settings.value("storage/macosDataRoot").toString(),
             root.filePath("missing-old-choice"));
    QVERIFY(resolve_macos_data_root("/Applications/Bugg.app/Contents/MacOS", settings,
                                    [](const QString&, const QString&,
                                       bool) -> std::optional<QString> { return std::nullopt; })
                .isEmpty());
  }

  void portable_bundle_ignores_saved_root_after_relocation() {
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const auto original = root.filePath("pack");
    const auto moved = root.filePath("解压后的整合包");
    const auto remembered = root.filePath("another-installation");
    QVERIFY(QDir().mkpath(original + "/Bugg.app/Contents/MacOS"));
    QVERIFY(QDir().mkpath(original + "/.minecraft/versions/bundled"));
    QVERIFY(QDir().mkpath(remembered));
    QVERIFY(QDir().rename(original, moved));
    QSettings settings(root.filePath("same-user.ini"), QSettings::IniFormat);
    settings.setValue("storage/macosDataRoot", remembered);
    QCOMPARE(resolve_macos_data_root(moved + "/Bugg.app/Contents/MacOS", settings, {}), moved);
    QCOMPARE(settings.value("storage/macosDataRoot").toString(), remembered);
    QSettings new_user(root.filePath("new-user.ini"), QSettings::IniFormat);
    QCOMPARE(resolve_macos_data_root(moved + "/Bugg.app/Contents/MacOS", new_user, {}), moved);
    QVERIFY(new_user.allKeys().isEmpty());
    QVERIFY(QFileInfo(moved + "/.minecraft/versions/bundled").isDir());
  }
};

QTEST_GUILESS_MAIN(StartupStorageTest)
#include "startup_storage_test.moc"
