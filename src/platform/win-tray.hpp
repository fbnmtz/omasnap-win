/** @fileoverview Windows System Tray icon and menu. */
#pragma once

#include <QObject>
#include <QSystemTrayIcon>
#include <QMenu>
#include <functional>

namespace platform {

class WinSystemTray : public QObject {
  Q_OBJECT
public:
  explicit WinSystemTray(QObject *parent = nullptr);
  ~WinSystemTray() override;

  void show();
  void hide();
  void showMessage(const QString &title, const QString &message,
                   QSystemTrayIcon::MessageIcon icon = QSystemTrayIcon::Information,
                   int msecs = 5000);

  std::function<void()> onSmartCapture;
  std::function<void()> onRegionCapture;
  std::function<void()> onWindowCapture;
  std::function<void()> onFullscreenCapture;
  std::function<void()> onScrollCapture;
  std::function<void()> onOpenImage;
  std::function<void()> onOpenClipboard;
  std::function<void()> onExit;

private:
  QSystemTrayIcon *trayIcon_ = nullptr;
  QMenu *trayMenu_ = nullptr;
};

} // namespace platform
