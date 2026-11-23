/** @fileoverview Windows clipboard implementation for images and text. */
#pragma once

#include <QImage>
#include <QString>

namespace platform {

bool winCopyImageToClipboard(const QImage &image, QString &error);
bool winCopyTextToClipboard(const QString &text, QString &error);
bool winLoadClipboardImage(QImage &image, QString &error, qint64 maxBytes = 256 * 1024 * 1024);

} // namespace platform
