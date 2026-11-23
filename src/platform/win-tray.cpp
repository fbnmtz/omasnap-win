/** @fileoverview System Tray implementation for Windows. */
#include "win-tray.hpp"

#include <QAction>
#include <QApplication>
#include <QPainter>
#include <QPixmap>

namespace platform {

namespace {

QIcon createOmasnapTrayIcon() {
  QPixmap pixmap(32, 32);
  pixmap.fill(Qt::transparent);
  {
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);

    // Accent rounded rectangle
    p.setBrush(QColor(0x38, 0x8e, 0x3c)); // Omarchy green accent
    p.setPen(Qt::NoPen);
    p.drawRoundedRect(2, 2, 28, 28, 6, 6);

    // Viewfinder / aperture lines
    p.setPen(QPen(Qt::white, 2.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    // Top-left
    p.drawLine(8, 13, 8, 8);
    p.drawLine(8, 8, 13, 8);
    // Top-right
    p.drawLine(24, 13, 24, 8);
    p.drawLine(24, 8, 19, 8);
    // Bottom-left
    p.drawLine(8, 19, 8, 24);
    p.drawLine(8, 24, 13, 24);
    // Bottom-right
    p.drawLine(24, 19, 24, 24);
    p.drawLine(24, 24, 19, 24);
    // Center point
    p.setBrush(Qt::white);
    p.drawEllipse(QPointF(16, 16), 2, 2);
  }
  return QIcon(pixmap);
}

} // namespace

WinSystemTray::WinSystemTray(QObject *parent) : QObject(parent) {
  trayMenu_ = new QMenu();

  auto *actSmart = trayMenu_->addAction(QStringLiteral("Smart Capture (PrintScreen)"));
  connect(actSmart, &QAction::triggered, this, [this] { if (onSmartCapture) onSmartCapture(); });

  auto *actRegion = trayMenu_->addAction(QStringLiteral("Region Capture (Ctrl+Shift+S)"));
  connect(actRegion, &QAction::triggered, this, [this] { if (onRegionCapture) onRegionCapture(); });

  auto *actWindow = trayMenu_->addAction(QStringLiteral("Window Capture (Alt+PrintScreen)"));
  connect(actWindow, &QAction::triggered, this, [this] { if (onWindowCapture) onWindowCapture(); });

  auto *actFullscreen = trayMenu_->addAction(QStringLiteral("Fullscreen Capture (Shift+PrintScreen)"));
  connect(actFullscreen, &QAction::triggered, this, [this] { if (onFullscreenCapture) onFullscreenCapture(); });

  auto *actScroll = trayMenu_->addAction(QStringLiteral("Scroll Capture..."));
  connect(actScroll, &QAction::triggered, this, [this] { if (onScrollCapture) onScrollCapture(); });

  trayMenu_->addSeparator();

  auto *actOpen = trayMenu_->addAction(QStringLiteral("Open Image File..."));
  connect(actOpen, &QAction::triggered, this, [this] { if (onOpenImage) onOpenImage(); });

  auto *actClip = trayMenu_->addAction(QStringLiteral("Open from Clipboard"));
  connect(actClip, &QAction::triggered, this, [this] { if (onOpenClipboard) onOpenClipboard(); });

  trayMenu_->addSeparator();

  auto *actExit = trayMenu_->addAction(QStringLiteral("Exit omasnap"));
  connect(actExit, &QAction::triggered, this, [this] { if (onExit) onExit(); else QCoreApplication::quit(); });

  trayIcon_ = new QSystemTrayIcon(createOmasnapTrayIcon(), this);
  trayIcon_->setContextMenu(trayMenu_);
  trayIcon_->setToolTip(QStringLiteral("omasnap - Screenshot & Annotation Overlay"));

  connect(trayIcon_, &QSystemTrayIcon::activated, this, [this](QSystemTrayIcon::ActivationReason reason) {
    if (reason == QSystemTrayIcon::Trigger || reason == QSystemTrayIcon::DoubleClick) {
      if (onSmartCapture)
        onSmartCapture();
    }
  });
}

WinSystemTray::~WinSystemTray() {
  hide();
}

void WinSystemTray::show() {
  if (trayIcon_)
    trayIcon_->show();
}

void WinSystemTray::hide() {
  if (trayIcon_)
    trayIcon_->hide();
}

void WinSystemTray::showMessage(const QString &title, const QString &message,
                                QSystemTrayIcon::MessageIcon icon, int msecs) {
  if (trayIcon_ && trayIcon_->isVisible())
    trayIcon_->showMessage(title, message, icon, msecs);
}

} // namespace platform
