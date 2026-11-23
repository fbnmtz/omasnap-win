/** @fileoverview Windows OCR implementation using Tesseract. */
#include "win-ocr.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryFile>

namespace platform {

namespace {

QString findTesseractBinary() {
  QString envPath = qEnvironmentVariable("TESSERACT_PATH");
  if (!envPath.isEmpty() && QFileInfo::exists(envPath))
    return envPath;

  QString inPath = QStandardPaths::findExecutable(QStringLiteral("tesseract"));
  if (!inPath.isEmpty())
    return inPath;

  const QStringList standardLocations = {
      QStringLiteral("C:/Program Files/Tesseract-OCR/tesseract.exe"),
      QStringLiteral("C:/Program Files (x86)/Tesseract-OCR/tesseract.exe"),
      QDir::homePath() + QStringLiteral("/AppData/Local/Programs/Tesseract-OCR/tesseract.exe")};

  for (const QString &loc : standardLocations) {
    if (QFileInfo::exists(loc))
      return loc;
  }
  return {};
}

} // namespace

QString winRecognizeText(const QImage &image, QString &error) {
  if (image.isNull()) {
    error = QStringLiteral("Cannot recognize text from empty image");
    return {};
  }

  const QString tesseract = findTesseractBinary();
  if (tesseract.isEmpty()) {
    error = QStringLiteral(
        "Tesseract OCR executable not found. Install Tesseract OCR for Windows "
        "or add it to PATH.");
    return {};
  }

  QTemporaryFile tempImage(QDir::tempPath() + QStringLiteral("/omasnap_ocr_XXXXXX.png"));
  if (!tempImage.open()) {
    error = QStringLiteral("Could not create temporary image for OCR");
    return {};
  }
  tempImage.close();

  if (!image.save(tempImage.fileName(), "PNG")) {
    error = QStringLiteral("Could not write temporary image for OCR");
    return {};
  }

  const QString langs = qEnvironmentVariable("OMASNAP_OCR_LANGS",
                        qEnvironmentVariable("OMARCHY_OCR_LANGS", QStringLiteral("eng")));

  QProcess process;
  process.start(tesseract, {tempImage.fileName(), QStringLiteral("stdout"),
                            QStringLiteral("-l"), langs});
  if (!process.waitForFinished(10000) || process.exitCode() != 0) {
    error = QStringLiteral("OCR recognition failed: %1")
                .arg(QString::fromUtf8(process.readAllStandardError()).trimmed());
    return {};
  }

  return QString::fromUtf8(process.readAllStandardOutput()).trimmed();
}

} // namespace platform
