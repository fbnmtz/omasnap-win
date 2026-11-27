/** @fileoverview Windows system integration implementation. */
#include "win-system.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocalSocket>
#include <QLocalServer>
#include <QProcess>
#include <QStandardPaths>
#include <QThread>

#include <windows.h>
#include <thread>
#include <chrono>

namespace platform {

QString winSecureRuntimeDirectory() {
  QString localApp = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
  if (localApp.isEmpty()) {
    localApp = QDir::tempPath() + QStringLiteral("/omasnap");
  } else {
    localApp += QStringLiteral("/temp");
  }
  QDir().mkpath(localApp);
  return localApp;
}

bool winEnsurePrivateDirectory(const QString &path) {
  if (path.isEmpty())
    return false;
  return QDir().mkpath(path);
}

bool winSpawnScrollInjector(
    std::shared_ptr<std::atomic<bool>> stop,
    std::shared_ptr<stitch::CaptureHandshake> handshake, int parkX, int parkY,
    stitch::Axis axis, const QString &outputName, QString &error) {
  Q_UNUSED(outputName);
  if (!stop || !handshake) {
    error = QStringLiteral("Invalid injector arguments");
    return false;
  }
  if (stop->load(std::memory_order_acquire))
    return false;

  std::thread worker([stop, handshake, parkX, parkY, axis]() {
    // Park mouse pointer inside target capture region
    SetCursorPos(parkX, parkY);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    // Cycle 1: announce unscrolled first frame
    std::uint64_t cycle = handshake->publishReady();

    while (true) {
      const std::optional<int> notches = handshake->waitForCapture(cycle, *stop);
      if (!notches)
        break;
      if (stop->load(std::memory_order_acquire))
        break;

      // Perform wheel scroll injection
      INPUT input{};
      input.type = INPUT_MOUSE;
      if (axis == stitch::Axis::Vertical) {
        input.mi.dwFlags = MOUSEEVENTF_WHEEL;
        input.mi.mouseData = static_cast<DWORD>(-WHEEL_DELTA * (*notches));
      } else {
        input.mi.dwFlags = MOUSEEVENTF_HWHEEL;
        input.mi.mouseData = static_cast<DWORD>(WHEEL_DELTA * (*notches));
      }
      SendInput(1, &input, sizeof(INPUT));

      // Settle delay so target page can redraw
      std::this_thread::sleep_for(std::chrono::milliseconds(30));

      if (stop->load(std::memory_order_acquire))
        break;

      cycle = handshake->publishReady();
    }

    stop->store(true, std::memory_order_release);
  });

  worker.detach();
  return true;
}

bool winDismissActiveOverlay() {
  QLocalSocket socket;
  socket.connectToServer(QStringLiteral("omasnap-dismiss"));
  if (socket.waitForConnected(200)) {
    char byte = 1;
    socket.write(&byte, 1);
    socket.waitForBytesWritten(200);
    socket.disconnectFromServer();
    return true;
  }
  return false;
}

void winSendNotification(const QString &title, const QString &message, const QString &imagePath) {
  Q_UNUSED(imagePath);
  // PowerShell notification toast fallback when Tray is not active
  QString script = QStringLiteral(
      "[Windows.UI.Notifications.ToastNotificationManager, Windows.UI.Notifications, ContentType = WindowsRuntime] > $null; "
      "$template = [Windows.UI.Notifications.ToastNotificationManager]::GetTemplateContent([Windows.UI.Notifications.ToastTemplateType]::ToastText02); "
      "$textNodes = $template.GetElementsByTagName('text'); "
      "$textNodes.Item(0).AppendChild($template.CreateTextNode('%1')) > $null; "
      "$textNodes.Item(1).AppendChild($template.CreateTextNode('%2')) > $null; "
      "$notifier = [Windows.UI.Notifications.ToastNotificationManager]::CreateToastNotifier('omasnap'); "
      "$notification = [Windows.UI.Notifications.ToastNotification]::new($template); "
      "$notifier.Show($notification);")
      .arg(title, message);

  QProcess::startDetached(QStringLiteral("powershell.exe"),
                          {QStringLiteral("-NoProfile"), QStringLiteral("-WindowStyle"),
                           QStringLiteral("Hidden"), QStringLiteral("-Command"), script});
}

} // namespace platform
