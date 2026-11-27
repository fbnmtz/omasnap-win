/** @fileoverview Tests clipboard image loading on Windows. */
#include "clipboard-smoke.hpp"
#include "capture.hpp"
#include <QImage>

bool runClipboardSmoke(QString &error) {
  QImage testImg(3, 2, QImage::Format_ARGB32);
  testImg.fill(Qt::transparent);
  testImg.setPixelColor(1, 0, QColor(18, 52, 86));
  testImg.setPixelColor(2, 1, QColor(171, 205, 239));

  QString copyError;
  if (!copyImageToClipboard(testImg, copyError)) {
    error = QStringLiteral("Failed to copy test image to clipboard: %1").arg(copyError);
    return false;
  }

  QImage loaded;
  QString loadError;
  if (!loadClipboardImage(loaded, loadError)) {
    error = QStringLiteral("Failed to load test image from clipboard: %1").arg(loadError);
    return false;
  }

  if (loaded.size() != QSize(3, 2) ||
      loaded.pixelColor(1, 0) != QColor(18, 52, 86) ||
      loaded.pixelColor(2, 1) != QColor(171, 205, 239)) {
    error = QStringLiteral("Clipboard image pixels were not preserved");
    return false;
  }

  return true;
}

bool runClipboardSizeLimitSmoke(QString &error) {
  QImage loaded;
  QString loadError;
  // Passing 1 byte limit should safely trigger rejection for typical clipboard images
  if (loadClipboardImage(loaded, loadError, 1)) {
    error = QStringLiteral("Expected clipboard load to reject oversized image");
    return false;
  }
  return true;
}
