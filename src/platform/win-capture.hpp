/** @fileoverview Windows screen capture and monitor probing. */
#pragma once

#include "capture.hpp"
#include <QImage>
#include <QString>
#include <memory>

namespace platform {

bool winProbeFocusedMonitor(MonitorInfo &monitor, QString &error, int timeoutMs = 1000);
bool winCaptureScreen(const QRect &logicalGeometry, qreal scale, QImage &image, QString &error);
bool winCaptureMonitor(const MonitorInfo &monitor, QImage &image, QString &error);

class WinOutputCapture {
public:
  WinOutputCapture();
  ~WinOutputCapture();
  WinOutputCapture(const WinOutputCapture &) = delete;
  WinOutputCapture &operator=(const WinOutputCapture &) = delete;

  [[nodiscard]] bool open(const QString &outputName, QString &error);
  [[nodiscard]] bool grab(QImage &image, QString &error, int timeoutMs = 2000);
  [[nodiscard]] bool isOpen() const;
  [[nodiscard]] bool sessionStopped() const;
  [[nodiscard]] QSize bufferSize() const;
  void close();

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace platform
