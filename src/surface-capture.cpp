/** @fileoverview Native output and continuous surface capture implementation. */
#include "capture.hpp"
#include "platform/win-capture.hpp"

// OutputCapture implementation delegating to WinOutputCapture
struct OutputCapture::State {
  platform::WinOutputCapture winCapture;
};

OutputCapture::OutputCapture() : state_(std::make_unique<State>()) {}
OutputCapture::~OutputCapture() = default;

bool OutputCapture::open(const QString &outputName, QString &error) {
  return state_->winCapture.open(outputName, error);
}

bool OutputCapture::grab(QImage &image, QString &error, int timeoutMs) {
  return state_->winCapture.grab(image, error, timeoutMs);
}

bool OutputCapture::isOpen() const {
  return state_ && state_->winCapture.isOpen();
}

bool OutputCapture::sessionStopped() const {
  return state_ && state_->winCapture.sessionStopped();
}

QSize OutputCapture::bufferSize() const {
  return state_ ? state_->winCapture.bufferSize() : QSize();
}

void OutputCapture::close() {
  if (state_)
    state_->winCapture.close();
}

bool captureOutputSurface(const MonitorInfo &monitor, QImage &image, QString &error) {
  return platform::winCaptureMonitor(monitor, image, error);
}
