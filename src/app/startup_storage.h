#pragma once

#include <QString>
#include <functional>
#include <optional>

class QSettings;

namespace bugg {
using StoragePrompt = std::function<std::optional<QString>(
    const QString& initial_directory, const QString& explanation, bool request_directory)>;

/// macOS startup policy before services exist: bundles outside /Applications use their
/// containing folder unchanged. /Applications installs reuse or prompt for a writable
/// data root saved in user settings. If macOS translocated the bundle, explains
/// how to reopen it from its real folder. Cancellation returns an empty path.
/// Dialogs run on the caller thread before any services exist.
QString resolve_macos_data_root(const QString& application_directory, QSettings& settings,
                                const StoragePrompt& prompt);

}  // namespace bugg
