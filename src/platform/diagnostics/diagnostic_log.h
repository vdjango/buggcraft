#ifndef BUGG_PLATFORM_DIAGNOSTICS_DIAGNOSTIC_LOG_H_
#define BUGG_PLATFORM_DIAGNOSTICS_DIAGNOSTIC_LOG_H_

#include <QJsonObject>
#include <QUrl>

namespace bugg {
/// No I/O. Removes credentials, query and fragment, retaining the resource route.
QString diagnostic_url(const QUrl& url);
/// Redacts diagnostic text before storage or export.
QString redact_diagnostic(QString text);
/// Thread-safe process journal; fields must exclude bodies and credentials.
void record_diagnostic(const QString& event, const QJsonObject& fields = {});
/// Thread-safe UTF-8 JSONL snapshot containing the complete process journal.
QByteArray diagnostic_snapshot();
/// Worker-only atomic checkpoint for the current and previous session.
/// Best effort: logging must never fail a download or settings save.
void checkpoint_diagnostics(const QString& cache_root);
}  // namespace bugg
#endif
