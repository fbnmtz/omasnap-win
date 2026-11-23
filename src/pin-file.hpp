/** @fileoverview Owns locks for pinned snapshot files. */
#pragma once

#include <QString>
#include <memory>
#include <cstdint>

struct OperationLog;

class PinSnapshotFile {
public:
  explicit PinSnapshotFile(QString path);
  ~PinSnapshotFile();

  PinSnapshotFile(const PinSnapshotFile &) = delete;
  PinSnapshotFile &operator=(const PinSnapshotFile &) = delete;

  [[nodiscard]] bool isLocked() const;
  [[nodiscard]] QString path() const { return path_; }
  [[nodiscard]] QString previewPath() const { return path_ + QStringLiteral(".preview.png"); }
  [[nodiscard]] static QString thumbnailPath(const QString &path) {
    return path + QStringLiteral(".thumb.png");
  }
  [[nodiscard]] static bool isOwnedPath(const QString &path);
  void preserveForEditor();
  void finishSavedPreview(const OperationLog &log, const QString &savedPath);

private:
  QString path_;
  std::intptr_t fd_ = -1;
  bool preserve_ = false;
};

[[nodiscard]] std::shared_ptr<PinSnapshotFile>
copyPinDocument(const QString &path, QString &error);
