/** @fileoverview Implements pinned snapshot and slot locking on Windows. */
#include "pin-file.hpp"

#include "capture.hpp"
#include "recent-snaps.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QString>
#include <QtLogging>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

PinSnapshotFile::PinSnapshotFile(QString path)
    : path_(QFileInfo(path).absoluteFilePath()) {
#ifdef _WIN32
  HANDLE h = CreateFileW(
      reinterpret_cast<const wchar_t *>(path_.utf16()),
      GENERIC_READ,
      FILE_SHARE_READ,
      NULL,
      OPEN_EXISTING,
      FILE_ATTRIBUTE_NORMAL,
      NULL);
  if (h != INVALID_HANDLE_VALUE) {
    fd_ = reinterpret_cast<std::intptr_t>(h);
  } else {
    fd_ = -1;
  }
#else
  int fd = ::open(QFile::encodeName(path_).constData(),
                  O_RDONLY | O_CLOEXEC | O_NOFOLLOW);
  if (fd < 0 || ::flock(fd, LOCK_SH | LOCK_NB) != 0) {
    if (fd >= 0)
      ::close(fd);
    fd_ = -1;
  } else {
    fd_ = fd;
  }
#endif
}

PinSnapshotFile::~PinSnapshotFile() {
  if (fd_ < 0)
    return;

#ifdef _WIN32
  HANDLE h = reinterpret_cast<HANDLE>(fd_);
  CloseHandle(h);
  fd_ = -1;

  if (!preserve_ && isOwnedPath(path_)) {
    HANDLE hEx = CreateFileW(
        reinterpret_cast<const wchar_t *>(path_.utf16()),
        GENERIC_READ | GENERIC_WRITE | DELETE,
        0, // Exclusive access
        NULL,
        OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL,
        NULL);
    if (hEx != INVALID_HANDLE_VALUE) {
      CloseHandle(hEx);
      QFile::remove(path_);
      QFile::remove(operationLogPath(path_));
      QFile::remove(thumbnailPath(path_));
      QFile::remove(previewPath());
      QFile::remove(operationLogPath(previewPath()));
    }
  }
#else
  int fd = static_cast<int>(fd_);
  const bool lastOwner = !preserve_ && ::flock(fd, LOCK_EX | LOCK_NB) == 0;
  if (lastOwner && isOwnedPath(path_)) {
    QFile::remove(path_);
    QFile::remove(operationLogPath(path_));
    QFile::remove(thumbnailPath(path_));
    QFile::remove(previewPath());
    QFile::remove(operationLogPath(previewPath()));
  }
  ::close(fd);
  fd_ = -1;
#endif
}

bool PinSnapshotFile::isLocked() const { return fd_ >= 0; }

bool PinSnapshotFile::isOwnedPath(const QString &path) {
  static const QRegularExpression internalName(
      QStringLiteral("^pin-[1-9][0-9]*-[1-9][0-9]*-[0-9a-f]{16}\\.png$"));
  const QFileInfo file(path);
  const QString runtime = secureRuntimeDirectory();
  return !runtime.isEmpty() && file.absolutePath() == runtime &&
         internalName.match(file.fileName()).hasMatch() && !file.isSymLink();
}

void PinSnapshotFile::preserveForEditor() { preserve_ = true; }

void PinSnapshotFile::finishSavedPreview(const OperationLog &log,
                                        const QString &savedPath) {
  OperationLog completed = log;
  completed.savedPath = savedPath;
  QString error;
  if (!saveOperationLog(operationLogPath(path_), completed, error))
    qWarning("Could not replace the originating preview: %s", qPrintable(error));
}

std::shared_ptr<PinSnapshotFile> copyPinDocument(const QString &path, QString &error) {
  OperationLog log;
  if (!loadSidecarOperationLog(path, log, error))
    return {};

  QString source = path;
  QString recentError;
  if (const auto recent = findRecentSnap(log.recentId, &recentError)) {
    if (!loadOperationLog(recent->logPath, log, error))
      return {};
    source = recent->sourcePath;
  }
  if (!recentError.isEmpty()) {
    error = recentError;
    return {};
  }

  log.savedPath.clear();
  const QString copy = pinnedSnapshotPath(1);
  if (copy.isEmpty() || !QFile::copy(source, copy)) {
    error = QStringLiteral("Could not retain the pinned capture for editing");
    return {};
  }
  auto document = std::make_shared<PinSnapshotFile>(copy);
  if (!document->isLocked()) {
    QFile::remove(copy);
    error = QStringLiteral("Could not lock the pinned document");
    return {};
  }
  if (!QFile::setPermissions(copy, QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
    error = QStringLiteral("Could not make the pinned document private");
    return {};
  }
  if (!saveOperationLog(operationLogPath(copy), log, error))
    return {};
  return document;
}
