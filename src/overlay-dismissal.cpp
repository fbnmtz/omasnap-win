/** @fileoverview Overlay dismissal via Qt Local IPC. */
#include "overlay-dismissal.hpp"

#include <QCoreApplication>
#include <QEvent>
#include <QKeyEvent>
#include <QLocalServer>
#include <QLocalSocket>
#include <QWidget>

namespace {
constexpr auto kServerName = "omasnap-dismiss";
}

OverlayDismissal::OverlayDismissal(QWidget &overlay)
    : QObject(&overlay), overlay_(overlay) {
  overlay_.installEventFilter(this);
  if (overlay_.isVisible())
    listen();
}

OverlayDismissal::~OverlayDismissal() {
  stop();
}

bool OverlayDismissal::eventFilter(QObject *watched, QEvent *event) {
  if (watched == &overlay_) {
    if (event->type() == QEvent::Show)
      listen();
    else if (event->type() == QEvent::Hide)
      stop();
  }
  return QObject::eventFilter(watched, event);
}

void OverlayDismissal::listen() {
  if (server_)
    return;

  QLocalServer::removeServer(QLatin1String(kServerName));
  server_ = new QLocalServer(this);
  if (!server_->listen(QLatin1String(kServerName))) {
    delete server_;
    server_ = nullptr;
    return;
  }

  connect(server_, &QLocalServer::newConnection, this, [this] {
    bool requested = false;
    while (server_ && server_->hasPendingConnections()) {
      QLocalSocket *client = server_->nextPendingConnection();
      if (client) {
        requested = true;
        client->disconnectFromServer();
        client->deleteLater();
      }
    }
    if (requested && overlay_.isVisible()) {
      QKeyEvent escape(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
      QCoreApplication::sendEvent(&overlay_, &escape);
    }
  });
}

void OverlayDismissal::stop() {
  if (server_) {
    server_->close();
    server_->deleteLater();
    server_ = nullptr;
    QLocalServer::removeServer(QLatin1String(kServerName));
  }
}

bool dismissActiveOverlay() {
  QLocalSocket socket;
  socket.connectToServer(QLatin1String(kServerName));
  if (socket.waitForConnected(200)) {
    char byte = 1;
    socket.write(&byte, 1);
    socket.waitForBytesWritten(200);
    socket.disconnectFromServer();
    return true;
  }
  return false;
}
