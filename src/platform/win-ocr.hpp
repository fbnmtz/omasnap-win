/** @fileoverview Windows OCR integration. */
#pragma once

#include <QImage>
#include <QString>

namespace platform {

QString winRecognizeText(const QImage &image, QString &error);

} // namespace platform
