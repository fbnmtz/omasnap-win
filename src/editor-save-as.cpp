/** @fileoverview Nonblocking Save As for overlay and windowed editors on Windows. */
#include "editor.hpp"
#include "capture.hpp"
#include "overlay-chrome.hpp"
#include "pin.hpp"
#include "recent-snaps.hpp"
#include "pin-file.hpp"

#include <QDialog>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QGuiApplication>
#include <QObject>
#include <QPromise>
#include <QString>
#include <QTimer>
#include <Qt>
#include <QtTypes>
#include <QtLogging>
#include <QtConcurrent/QtConcurrentRun>

void CaptureEditor::cancelSaveAs() {
  ++saveAsRequest_;
  if (saveAsActive_) {
    saveAsActive_ = false;
    busy_ = false;
  }
  if (saveAsDialog_) {
    saveAsDialog_->reject();
    saveAsDialog_->deleteLater();
    saveAsDialog_.clear();
  }
}

void CaptureEditor::saveAs() {
  if (busy_ || dragging_ || panning_ || configuredCustomDefaultPending_ ||
      phase_ != Phase::Edit || selection_.isEmpty())
    return;
  busy_ = true;
  saveAsActive_ = true;
  const quint64 request = ++saveAsRequest_;
  setStatus(QStringLiteral("Choosing a save destination…"));
  const QString appSlug =
      appFilenameSlug(dominantAppClass(capture_.windows, selection_));
  auto *watcher = new QFutureWatcher<QString>(this);
  connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher, request] {
    const QString suggested = watcher->result();
    watcher->deleteLater();
    if (request == saveAsRequest_)
      showSaveAsDialog(suggested);
  });

  watcher->setFuture(QtConcurrent::run([appSlug, directory = saveAsDirectory_] {
    const QString suggested = suggestedScreenshotPath(appSlug);
    return directory.isEmpty()
               ? suggested
               : QDir(directory).filePath(QFileInfo(suggested).fileName());
  }));
}

void CaptureEditor::showSaveAsDialog(const QString &suggested) {
  auto *dialog = new QFileDialog(windowedPresentation_ ? this : nullptr,
                                 QStringLiteral("Save screenshot as"), suggested,
                                 QStringLiteral("PNG image (*.png)"));
  saveAsDialog_ = dialog;
  const quint64 request = saveAsRequest_;
  dialog->setObjectName(QStringLiteral("omasnap-save-as"));
  dialog->setScreen(screen());
  dialog->setFont(chromeFont(13));
  dialog->resize(760, 520);
  dialog->setAttribute(Qt::WA_DeleteOnClose);
  dialog->setAttribute(Qt::WA_QuitOnClose, false);
  dialog->setOption(QFileDialog::DontUseNativeDialog);
  dialog->setAcceptMode(QFileDialog::AcceptSave);
  dialog->setFileMode(QFileDialog::AnyFile);
  dialog->setDefaultSuffix(QStringLiteral("png"));
  dialog->setWindowModality(Qt::ApplicationModal);
  connect(this, &QObject::destroyed, dialog, &QObject::deleteLater);
  connect(dialog, &QDialog::finished, this, [this, dialog, request](int result) {
    if (request != saveAsRequest_)
      return;
    const QString path = result == QDialog::Accepted
                             ? dialog->selectedFiles().value(0)
                             : QString();
    connect(dialog, &QObject::destroyed, this, [this, path, request] {
      QTimer::singleShot(0, this, [this, path, request] {
        if (request != saveAsRequest_)
          return;
        if (!windowedPresentation_) {
          show();
        }
        raise();
        activateWindow();
        restoreSaveAsFocus();
        if (path.isEmpty()) {
          saveAsActive_ = false;
          busy_ = false;
          setStatus(QStringLiteral("Save As cancelled"));
          return;
        }
        if (QFileInfo(path).suffix().compare(QStringLiteral("png"),
                                            Qt::CaseInsensitive) != 0) {
          saveAsActive_ = false;
          busy_ = false;
          setStatus(QStringLiteral("Save As only writes PNG; choose a .png filename"));
          return;
        }
        if (textEditing())
          acceptText();
        saveAsToPath(path);
      });
    });
    dialog->deleteLater();
  });
  if (!windowedPresentation_) {
    hide();
  }
  dialog->open();
}

void CaptureEditor::saveAsToPath(const QString &path) {
  if (dragging_ || panning_ || configuredCustomDefaultPending_)
    return;
  endNudgeRun();
  busy_ = true;
  saveAsActive_ = true;
  const quint64 request = saveAsRequest_;
  setStatus(QStringLiteral("Saving screenshot…"));
  auto *watcher = new QFutureWatcher<QString>(this);
  connect(watcher, &QFutureWatcher<QString>::resultReadyAt, this,
          [this, watcher, request] {
    const QString error = watcher->result();
    watcher->deleteLater();
    if (request != saveAsRequest_)
      return;
    saveAsActive_ = false;
    busy_ = false;
    if (!error.isEmpty()) {
      setStatus(error);
      return;
    }
    close();
  });
  saveAsDirectory_ = QFileInfo(path).absolutePath();
  saveAsFuture_ = QtConcurrent::run(
      [capture = capture_, selection = selection_, annotations = annotations_,
       background = backgroundStyle_, shadow = imageShadow_,
       boundary = canvasBoundaryMode_, backdrop = customBackdrop_,
       source = pristineSource_, log = currentOperationLog(),
       previous = editingRecent_, document = pinDocument_,
       launcher = processLauncher_, path](QPromise<QString> &completion) {
    RecentSnapWriter recent(log.recentId);
    const QImage image = renderCapture(capture, selection, annotations,
                                       background, shadow, boundary, backdrop);
    QString error;
    if (savePngFile(image, path, error)) {
      bool announced = true;
      if (notifySavedCaptures()) {
        sendCaptureNotification(QStringLiteral("Screenshot saved"), path,
                                log.recentId, launcher);
      } else if (launchPinnedCapture(
                     image, renderedCaptureLogicalSize(capture, image.size()), false,
                     PinLifetime::Timed, error, launcher, log.recentId, path)
                     .isEmpty()) {
        announced = false;
        error = QStringLiteral("Saved to %1, but could not show its preview: %2")
                    .arg(path, error);
      }
      if (announced && document)
        document->finishSavedPreview(log, path);
    }
    completion.addResult(error);
    QString recentError;
    if (!recent.record(source, log, image, recentError,
                       previous ? &*previous : nullptr))
      qWarning("Could not retain Save As capture: %s", qPrintable(recentError));
  });
  watcher->setFuture(saveAsFuture_);
}
