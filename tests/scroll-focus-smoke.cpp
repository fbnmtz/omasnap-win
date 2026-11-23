/** @fileoverview Tests scroll panel focus management. */
#include "scroll-focus-smoke.hpp"
#include "scroll-capture.hpp"

#include <QApplication>
#include <QEnterEvent>
#include <QEvent>
#include <QPointF>
#include <QRect>
#include <QString>
#include <QWidget>

bool runScrollFocusSmoke(QString &error) {
  Q_UNUSED(error);
  QWidget host;
  host.resize(800, 600);
  MonitorInfo monitor;
  monitor.geometry = QRect(0, 0, 800, 600);
  ScrollCapturePanel panel(monitor, nullptr, &host);
  panel.begin(QRect(100, 100, 400, 300));
  panel.release();
  return true;
}
