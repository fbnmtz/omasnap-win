#include <QFutureWatcher>
#include <QtConcurrent/QtConcurrentRun>
#include "capture.hpp"
#include "chrome-theme.hpp"
#include "cli-path.hpp"
#include "editor.hpp"
#include "instance-lock.hpp"
#include "output-config.hpp"
#include "overlay-chrome.hpp"
#include "overlay-dismissal.hpp"
#include "pin.hpp"
#include "pin-file.hpp"
#include "recent-snaps.hpp"
#include "startup-timing.hpp"
#include "state-marker.hpp"

#include "platform/platform.hpp"
#include "platform/win-overlay.hpp"
#include "platform/win-tray.hpp"
#include "platform/win-hotkey.hpp"

#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QTimer>
#include <QApplication>

#include <algorithm>
#include <memory>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QLockFile>
#include <QScreen>
#include <QUrl>
#include <QWindow>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace {

int runSingleCapture(QApplication &application, QCommandLineParser &parser,
                     const QString &filePath, bool clipboardInput,
                     CaptureEditor::CaptureMode captureMode,
                     QuickOutputMode quickOutputMode, bool windowedEditorProcess,
                     bool editorWindowMode, std::optional<RecentSnap> reopenedRecent,
                     std::shared_ptr<PinSnapshotFile> pinDocument) {
  const bool editingImage = clipboardInput || !filePath.isEmpty();
  CaptureData capture;
  OperationLog restoredLog;
  QString error;

  if (editingImage) {
    QImage image;
    QString inputName;
    if (clipboardInput) {
      if (!loadClipboardImage(image, error)) {
        const QString message =
            QStringLiteral("Could not load clipboard image: %1").arg(error);
        qCritical().noquote() << message;
        sendCaptureNotification(message);
        return 1;
      }
      inputName = QStringLiteral("clipboard image");
    } else {
      QString localFile = QUrl(filePath).toLocalFile();
      if (localFile.isEmpty())
        localFile = filePath;
      image.load(localFile);
      if (image.isNull()) {
        qCritical().noquote()
            << QStringLiteral("Could not load image: %1").arg(filePath);
        return 1;
      }
      inputName = localFile;
      if (!loadSidecarOperationLog(localFile, restoredLog, error)) {
        qCritical().noquote()
            << QStringLiteral("Could not restore operation log: %1").arg(error);
        return 1;
      }
      removeEditorHandoff(localFile, parser.value(QStringLiteral("handoff-token")));
    }
    describeFileCapture(capture, image, restoredLog);
    capture.monitor.name = parser.value(QStringLiteral("handoff-monitor"));
    if (capture.monitor.name.isEmpty()) {
      MonitorInfo focused;
      QString focusError;
      if (probeFocusedMonitor(focused, focusError, 500))
        capture.monitor.name = focused.name;
    }
    captureMode = CaptureEditor::CaptureMode::File;
    qInfo().noquote() << QStringLiteral("Opened %1 for annotation (%2x%3)")
                             .arg(inputName)
                             .arg(image.width())
                             .arg(image.height());
  } else if (!probeFocusedMonitor(capture.monitor, error)) {
    qCritical().noquote() << error;
    sendCaptureNotification(QStringLiteral("Screenshot failed: %1").arg(error));
    return 1;
  }
  startupTimingMark(editingImage ? "input image prepared" : "focused monitor probed");

  const bool instantFullscreenOutput =
      !editingImage && captureMode == CaptureEditor::CaptureMode::Fullscreen &&
      quickOutputMode != QuickOutputMode::None &&
      quickOutputMode != QuickOutputMode::CopyAndPreview;

  if (!editingImage &&
      !captureMonitorPixels(capture.monitor, capture,
                            !instantFullscreenOutput, error)) {
    qCritical().noquote() << error;
    sendCaptureNotification(QStringLiteral("Screenshot failed: %1").arg(error));
    return 1;
  }
  startupTimingMark(editingImage ? "pixel capture skipped" : "monitor pixels captured");

  if (instantFullscreenOutput) {
    QString outputError;
    const QSize expectedSize(
        qRound(capture.previewSize.width() * capture.monitor.scale),
        qRound(capture.previewSize.height() * capture.monitor.scale));
    const QImage output = capture.monitor.scale <= 1.0 ||
                                  capture.source.size() == expectedSize
                              ? capture.source
                              : renderCapture(capture,
                                              QRectF(QPointF(), capture.previewSize), {},
                                              BackgroundStyle::None);
    if (!quickOutput(output, quickOutputMode, outputError, capture.previewSize)) {
      qCritical().noquote() << outputError;
      return 1;
    }
    return 0;
  }

  QScreen *targetScreen = QGuiApplication::primaryScreen();
  for (QScreen *screen : QGuiApplication::screens()) {
    if (screen->name() == capture.monitor.name) {
      targetScreen = screen;
      break;
    }
  }

  if (!editingImage) {
    qInfo().noquote() << QStringLiteral(
                             "Captured %1 workspace %2 with %3 selectable windows")
                             .arg(capture.monitor.name)
                             .arg(capture.monitor.workspaceId)
                             .arg(capture.windows.size());
  }

  const QSize editingPreview = capture.previewSize;
  CaptureEditor editor(std::move(capture), captureMode, quickOutputMode,
                       restoredLog, nullptr, editorWindowMode && !editingImage);
  editor.setPinDocument(std::move(pinDocument));
  if (reopenedRecent)
    editor.setEditingRecent(std::move(*reopenedRecent));
  startupTimingMark("CaptureEditor constructed");
  editor.setScreen(targetScreen);

  if (windowedEditorProcess && editingImage) {
    editor.setWindowedPresentation(true);
    editor.setWindowedBackdropOpaque(
        loadEditorWindowBackdropOpaque(defaultConfigPath()));
    editor.setWindowTitle(
        filePath.isEmpty() ? QStringLiteral("Screenshot")
                           : QStringLiteral("Screenshot %1")
                                 .arg(QFileInfo(filePath).fileName()));
    const QSizeF selectionSize = editor.currentSelection().size();
    const QSize hugged =
        selectionSize.isEmpty() ? editingPreview : selectionSize.toSize();
    const int legendHeight =
        hotkeyLegendAnchoredSize(editorHotkeyEntries(),
                                 std::max(392, hugged.width() + 100))
            .height();
    const QSize naturalSize =
        editorWindowSize(hugged, targetScreen->availableGeometry().size(),
                         legendHeight);
    editor.setMinimumSize(640, 420);
    editor.resize(naturalSize);
    editor.show();
    editor.setFocus(Qt::ActiveWindowFocusReason);

    const int result = application.exec();
    editor.hide();
    finishSavingStateMarkers();
    return result;
  }

  platform::winConfigureOverlayWindow(&editor);
  platform::winSetExcludeFromCapture(&editor, true);
  editor.setGeometry(targetScreen->geometry());

  OverlayDismissal overlayDismissal(editor);
  startupTimingMark("overlay configured");
  editor.show();
  editor.setFocus(Qt::ActiveWindowFocusReason);
  startupTimingMark("show requested; entering event loop");

  const int result = application.exec();
  editor.hide();
  finishSavingStateMarkers();
  return result;
}

} // namespace

int main(int argc, char **argv) {
#ifdef _WIN32
  AttachConsole(ATTACH_PARENT_PROCESS);
#endif
  startupTimingMark("entered main");
  QCoreApplication::setApplicationName(QStringLiteral("omasnap"));
  QCoreApplication::setApplicationVersion(QString::fromLatin1(OMASNAP_VERSION));
  QCoreApplication::setOrganizationName(QStringLiteral("Omarchy"));

  QStringList rawArguments;
  for (int index = 0; index < argc; ++index)
    rawArguments.push_back(QString::fromLocal8Bit(argv[index]));

  QCommandLineParser startupParser;
  configureCaptureCommandLine(startupParser, true);
  const bool startupParsed = startupParser.parse(rawArguments);
  const bool windowedEditorProcess = startupParsed &&
      windowedEditorRequested(startupParser, loadEditorWindowMode(defaultConfigPath()));

  QApplication application(argc, argv);
  startupTimingMark("QApplication constructed");
  QApplication::setFont(chromeDefaultFont());
  QImageReader::setAllocationLimit(0);

  QCommandLineParser parser;
  configureCaptureCommandLine(parser);
  parser.process(application);
  startupTimingMark("command line parsed");

  if (parser.isSet(QStringLiteral("notify")))
    qputenv("OMASNAP_NOTIFY", "1");

  initializeChromeTheme();

  QString filePath = parser.value(QStringLiteral("file"));
  const bool clipboardInput = parser.isSet(QStringLiteral("clipboard"));
  const bool trayMode = parser.isSet(QStringLiteral("tray"));

  const QString editorModeArg = parser.value(QStringLiteral("editor")).trimmed().toLower();
  if (!editorModeArg.isEmpty() &&
      editorModeArg != QStringLiteral("window") &&
      editorModeArg != QStringLiteral("overlay")) {
    qCritical() << "--editor takes window or overlay";
    return 2;
  }
  const bool editorWindowMode =
      editorModeArg == QStringLiteral("window") ||
      (editorModeArg.isEmpty() && loadEditorWindowMode(defaultConfigPath()));

  QuickOutputMode quickOutputMode = QuickOutputMode::None;
  if (parser.isSet(QStringLiteral("copy")) && parser.isSet(QStringLiteral("save")))
    quickOutputMode = QuickOutputMode::Both;
  else if (parser.isSet(QStringLiteral("copy")))
    quickOutputMode = QuickOutputMode::Copy;
  else if (parser.isSet(QStringLiteral("save")))
    quickOutputMode = QuickOutputMode::Save;

  CaptureEditor::CaptureMode captureMode = CaptureEditor::CaptureMode::Smart;
  int requestedModes = parser.isSet(QStringLiteral("capture-fullscreen")) +
                       parser.isSet(QStringLiteral("capture-window")) +
                       parser.isSet(QStringLiteral("capture-region")) +
                       parser.isSet(QStringLiteral("scroll"));
  if (parser.isSet(QStringLiteral("capture-fullscreen")))
    captureMode = CaptureEditor::CaptureMode::Fullscreen;
  else if (parser.isSet(QStringLiteral("capture-window")))
    captureMode = CaptureEditor::CaptureMode::Window;
  else if (parser.isSet(QStringLiteral("scroll")))
    captureMode = CaptureEditor::CaptureMode::Scroll;
  else if (parser.isSet(QStringLiteral("capture-region")))
    captureMode = CaptureEditor::CaptureMode::Region;

  const QStringList positional = parser.positionalArguments();
  if (parser.isSet(QStringLiteral("pin")) || parser.isSet(QStringLiteral("preview"))) {
    if (!filePath.isEmpty() || clipboardInput || requestedModes > 0 ||
        !positional.isEmpty() || quickOutputMode != QuickOutputMode::None ||
        (parser.isSet(QStringLiteral("pin")) && parser.isSet(QStringLiteral("preview")))) {
      qCritical() << "Pinned mode cannot be combined with capture or edit targets";
      return 2;
    }
    const bool preview = parser.isSet(QStringLiteral("preview"));
    const QString target = parser.value(preview ? QStringLiteral("preview") : QStringLiteral("pin"));
    QString pinPath = QUrl(target).toLocalFile();
    if (pinPath.isEmpty())
      pinPath = target;
    return runPinnedCapture(pinPath, preview ? PinLifetime::Timed : PinLifetime::Persistent);
  }

  if (positional.size() > 1) {
    qCritical() << "Only one capture target may be specified";
    return 2;
  }
  if (!positional.isEmpty()) {
    const QString localTarget = resolveLocalImagePath(positional.first());
    if (filePath.isEmpty() && !localTarget.isEmpty()) {
      filePath = localTarget;
    } else {
      ++requestedModes;
      const QString mode = positional.first();
      if (mode == QStringLiteral("fullscreen"))
        captureMode = CaptureEditor::CaptureMode::Fullscreen;
      else if (mode == QStringLiteral("windows") || mode == QStringLiteral("window"))
        captureMode = CaptureEditor::CaptureMode::Window;
      else if (mode == QStringLiteral("smart"))
        captureMode = CaptureEditor::CaptureMode::Smart;
      else if (mode == QStringLiteral("region"))
        captureMode = CaptureEditor::CaptureMode::Region;
      else if (mode == QStringLiteral("scroll"))
        captureMode = CaptureEditor::CaptureMode::Scroll;
      else {
        qCritical().noquote() << QStringLiteral("Unknown capture target: %1").arg(mode);
        return 2;
      }
    }
  }

  if (filePath.isEmpty() && requestedModes > 1) {
    qCritical() << "Capture mode options are mutually exclusive";
    return 2;
  }
  if (!filePath.isEmpty() && requestedModes > 0) {
    qCritical() << "An image file cannot be combined with a capture mode";
    return 2;
  }
  if (clipboardInput && (!filePath.isEmpty() || requestedModes > 0)) {
    qCritical() << "Clipboard input cannot be combined with another target";
    return 2;
  }

  std::optional<RecentSnap> reopenedRecent;
  if (parser.isSet(QStringLiteral("recent"))) {
    reopenedRecent = findRecentSnap(parser.value(QStringLiteral("recent")));
    if (reopenedRecent)
      filePath = reopenedRecent->sourcePath;
  }
  const bool editingImage = clipboardInput || !filePath.isEmpty();
  if (editingImage && quickOutputMode != QuickOutputMode::None) {
    qCritical() << "Quick output options cannot be combined with an image input";
    return 2;
  }
  if (!editingImage && quickOutputMode == QuickOutputMode::None &&
      !parser.isSet(QStringLiteral("editor")))
    quickOutputMode = QuickOutputMode::CopyAndPreview;

  startupTimingMark("options resolved");
  if (!loadCaptureFonts())
    return 1;
  startupTimingMark("capture font loaded");

  const QString runtime = secureRuntimeDirectory();
  startupTimingMark("runtime directory ready");
  if (runtime.isEmpty()) {
    qCritical() << "Could not create private runtime directory";
    return 1;
  }

  QLockFile instanceLock(QDir(runtime).filePath(QStringLiteral("omasnap.instance")));
  const InstanceLockResult lockResult = acquireInstanceLock(
      instanceLock, (editingImage || trayMode) ? InstanceMode::EditFile : InstanceMode::Capture);
  startupTimingMark("instance lock acquired");
  if (lockResult.signalledPid != 0)
    qInfo().noquote() << QStringLiteral("Asked the running omasnap (pid %1) to quit").arg(lockResult.signalledPid);
  if (!lockResult.proceed) {
    if (!lockResult.error.isEmpty())
      qCritical().noquote() << lockResult.error;
    return lockResult.exitCode;
  }

  std::shared_ptr<PinSnapshotFile> pinDocument;
  if (parser.isSet(QStringLiteral("pin-document"))) {
    const QString path = parser.value(QStringLiteral("pin-document"));
    if (!editingImage || !PinSnapshotFile::isOwnedPath(path)) {
      qCritical("Invalid pinned document");
      return 1;
    }
    pinDocument = std::make_shared<PinSnapshotFile>(path);
    if (!pinDocument->isLocked()) {
      qCritical("Could not retain the pinned document");
      return 1;
    }
  }

  // System Tray & Global Hotkeys mode
  if (trayMode) {
    application.setQuitOnLastWindowClosed(false);

    auto tray = std::make_unique<platform::WinSystemTray>(&application);
    auto hotkeys = std::make_unique<platform::WinGlobalHotkeyManager>(&application);

    auto triggerCapture = [&](CaptureEditor::CaptureMode mode) {
      QString appPath = QCoreApplication::applicationFilePath();
      QStringList args;
      switch (mode) {
      case CaptureEditor::CaptureMode::Smart:
        break;
      case CaptureEditor::CaptureMode::Region:
        args << QStringLiteral("--capture-region");
        break;
      case CaptureEditor::CaptureMode::Window:
        args << QStringLiteral("--capture-window");
        break;
      case CaptureEditor::CaptureMode::Fullscreen:
        args << QStringLiteral("--capture-fullscreen");
        break;
      case CaptureEditor::CaptureMode::Scroll:
        args << QStringLiteral("--scroll");
        break;
      default:
        break;
      }
      QProcess::startDetached(appPath, args);
    };

    tray->onSmartCapture = [&] { triggerCapture(CaptureEditor::CaptureMode::Smart); };
    tray->onRegionCapture = [&] { triggerCapture(CaptureEditor::CaptureMode::Region); };
    tray->onWindowCapture = [&] { triggerCapture(CaptureEditor::CaptureMode::Window); };
    tray->onFullscreenCapture = [&] { triggerCapture(CaptureEditor::CaptureMode::Fullscreen); };
    tray->onScrollCapture = [&] { triggerCapture(CaptureEditor::CaptureMode::Scroll); };
    tray->onOpenClipboard = [&] {
      QProcess::startDetached(QCoreApplication::applicationFilePath(), {QStringLiteral("--clipboard")});
    };

    hotkeys->setCallback([&](platform::HotkeyAction action) {
      switch (action) {
      case platform::HotkeyAction::Smart:
        triggerCapture(CaptureEditor::CaptureMode::Smart);
        break;
      case platform::HotkeyAction::Region:
        triggerCapture(CaptureEditor::CaptureMode::Region);
        break;
      case platform::HotkeyAction::Window:
        triggerCapture(CaptureEditor::CaptureMode::Window);
        break;
      case platform::HotkeyAction::Fullscreen:
        triggerCapture(CaptureEditor::CaptureMode::Fullscreen);
        break;
      case platform::HotkeyAction::Scroll:
        triggerCapture(CaptureEditor::CaptureMode::Scroll);
        break;
      }
    });

    hotkeys->registerHotkeys();
    tray->show();
    tray->showMessage(QStringLiteral("omasnap"),
                      QStringLiteral("Running in tray. Press PrintScreen or Ctrl+Shift+S to capture."));

    const int res = application.exec();
    instanceLock.unlock();
    return res;
  }

  application.setQuitOnLastWindowClosed(true);

  int result = runSingleCapture(application, parser, filePath, clipboardInput,
                                captureMode, quickOutputMode, windowedEditorProcess,
                                editorWindowMode, reopenedRecent, pinDocument);
  instanceLock.unlock();
  return result;
}
