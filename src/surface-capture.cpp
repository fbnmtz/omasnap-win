/** @fileoverview Native output and continuous surface capture implementation. */
#include "capture.hpp"
#include "platform/win-capture.hpp"
#include <QTransform>

enum OutputTransform {
  TransformNormal = 0,
  Transform90 = 1,
  Transform180 = 2,
  Transform270 = 3,
  TransformFlipped = 4,
  TransformFlipped90 = 5,
  TransformFlipped180 = 6,
  TransformFlipped270 = 7
};

QImage normalizeWaylandCapture(const QImage &image, std::uint32_t transform) {
  const auto rotated = [&image](qreal degrees) {
    return image.transformed(QTransform().rotate(degrees));
  };
  const auto flipped = [](const QImage &source) {
    return source.transformed(QTransform().scale(-1, 1));
  };
  switch (transform) {
  case TransformNormal:
    return image;
  case Transform90:
    return rotated(90);
  case Transform180:
    return rotated(180);
  case Transform270:
    return rotated(-90);
  case TransformFlipped:
    return flipped(image);
  case TransformFlipped90:
    return flipped(rotated(90));
  case TransformFlipped180:
    return flipped(rotated(180));
  case TransformFlipped270:
    return flipped(rotated(-90));
  default:
    return {};
  }
}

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
