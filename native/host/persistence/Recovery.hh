// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QString>
#include <QUuid>
#include <optional>
#include <vector>
class QWidget;
namespace bts {
struct RecoveryEntry {
  QString path, source, time;
  QUuid project;
};
class RecoveryStore {
 public:
  explicit RecoveryStore(QString root);
  const QString &directory() const
  {
    return root_;
  }
  QString next_path(const QUuid &) const;
  void record(const QUuid &, const QString &snapshot, const QString &source) const;
  std::vector<RecoveryEntry> entries() const;
  // Touches a marker beside the snapshots when the session ends cleanly. Snapshots written
  // after the marker come from a session that did not.
  void mark_clean_exit() const;
  // The newest snapshot, if it is newer than the last clean exit and its notice key is not
  // `dismissed`.
  std::optional<RecoveryEntry> unclean_entry(const QString &dismissed) const;
  static QString notice_key(const RecoveryEntry &);

 private:
  QString root_;
};
QString choose_recovery(QWidget *, const RecoveryStore &);
}  // namespace bts
