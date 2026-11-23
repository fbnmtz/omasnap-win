/** @fileoverview Native Windows clipboard integration. */
#include "win-clipboard.hpp"

#include <QBuffer>
#include <QClipboard>
#include <QGuiApplication>
#include <QMimeData>
#include <QImageReader>

#include <windows.h>

namespace platform {

namespace {

UINT getPngClipboardFormat() {
  static const UINT format = RegisterClipboardFormatW(L"PNG");
  return format;
}

} // namespace

bool winCopyImageToClipboard(const QImage &image, QString &error) {
  if (image.isNull()) {
    error = QStringLiteral("Cannot copy null image to clipboard");
    return false;
  }

  // 1. First set via Qt clipboard
  QClipboard *clipboard = QGuiApplication::clipboard();
  if (clipboard) {
    clipboard->setImage(image);
  }

  // 2. Encode to PNG for Windows applications supporting PNG format
  QByteArray pngData;
  QBuffer buffer(&pngData);
  buffer.open(QIODevice::WriteOnly);
  if (!image.save(&buffer, "PNG")) {
    error = QStringLiteral("Failed to encode image to PNG for clipboard");
    return false;
  }
  buffer.close();

  // 3. Set CF_DIBV5 and PNG via Win32 for universal compatibility
  if (OpenClipboard(NULL)) {
    EmptyClipboard();

    UINT pngFormat = getPngClipboardFormat();
    if (pngFormat != 0) {
      HGLOBAL hPng = GlobalAlloc(GMEM_MOVEABLE, pngData.size());
      if (hPng) {
        void *pPng = GlobalLock(hPng);
        if (pPng) {
          std::memcpy(pPng, pngData.constData(), pngData.size());
          GlobalUnlock(hPng);
          SetClipboardData(pngFormat, hPng);
        } else {
          GlobalFree(hPng);
        }
      }
    }

    // Prepare DIBV5
    QImage argb = image.convertToFormat(QImage::Format_ARGB32);
    int width = argb.width();
    int height = argb.height();
    DWORD imageSize = static_cast<DWORD>(width * height * 4);
    DWORD totalSize = sizeof(BITMAPV5HEADER) + imageSize;

    HGLOBAL hDib = GlobalAlloc(GMEM_MOVEABLE, totalSize);
    if (hDib) {
      auto *pDib = static_cast<BYTE *>(GlobalLock(hDib));
      if (pDib) {
        auto *bi = reinterpret_cast<BITMAPV5HEADER *>(pDib);
        std::memset(bi, 0, sizeof(BITMAPV5HEADER));
        bi->bV5Size = sizeof(BITMAPV5HEADER);
        bi->bV5Width = width;
        bi->bV5Height = height; // bottom-up
        bi->bV5Planes = 1;
        bi->bV5BitCount = 32;
        bi->bV5Compression = BI_BITFIELDS;
        bi->bV5RedMask   = 0x00FF0000;
        bi->bV5GreenMask = 0x0000FF00;
        bi->bV5BlueMask  = 0x000000FF;
        bi->bV5AlphaMask = 0xFF000000;

        BYTE *destBits = pDib + sizeof(BITMAPV5HEADER);
        for (int y = 0; y < height; ++y) {
          const uchar *srcLine = argb.scanLine(height - 1 - y);
          std::memcpy(destBits + y * width * 4, srcLine, width * 4);
        }

        GlobalUnlock(hDib);
        SetClipboardData(CF_DIBV5, hDib);
      } else {
        GlobalFree(hDib);
      }
    }

    CloseClipboard();
    return true;
  }

  // If Win32 OpenClipboard failed, verify if Qt set it
  if (clipboard && !clipboard->image().isNull())
    return true;

  error = QStringLiteral("Could not open Windows clipboard: error %1").arg(GetLastError());
  return false;
}

bool winCopyTextToClipboard(const QString &text, QString &error) {
  QClipboard *clipboard = QGuiApplication::clipboard();
  if (!clipboard) {
    error = QStringLiteral("Clipboard is not available");
    return false;
  }
  clipboard->setText(text);
  return true;
}

bool winLoadClipboardImage(QImage &image, QString &error, qint64 maxBytes) {
  QClipboard *clipboard = QGuiApplication::clipboard();
  if (clipboard) {
    const QMimeData *mime = clipboard->mimeData();
    if (mime && mime->hasImage()) {
      image = qvariant_cast<QImage>(mime->imageData());
      if (!image.isNull()) {
        if (static_cast<qint64>(image.sizeInBytes()) > maxBytes) {
          image = {};
          error = QStringLiteral("Clipboard image exceeds maximum size");
          return false;
        }
        return true;
      }
    }
  }

  // Fallback to Win32
  if (OpenClipboard(NULL)) {
    UINT pngFormat = getPngClipboardFormat();
    if (pngFormat && IsClipboardFormatAvailable(pngFormat)) {
      HANDLE hData = GetClipboardData(pngFormat);
      if (hData) {
        SIZE_T size = GlobalSize(hData);
        if (static_cast<qint64>(size) <= maxBytes) {
          void *data = GlobalLock(hData);
          if (data) {
            image.loadFromData(static_cast<const uchar *>(data), static_cast<int>(size), "PNG");
            GlobalUnlock(hData);
          }
        }
      }
    }

    if (image.isNull() && (IsClipboardFormatAvailable(CF_DIBV5) || IsClipboardFormatAvailable(CF_DIB))) {
      UINT format = IsClipboardFormatAvailable(CF_DIBV5) ? CF_DIBV5 : CF_DIB;
      HANDLE hData = GetClipboardData(format);
      if (hData) {
        void *data = GlobalLock(hData);
        if (data) {
          auto *bih = static_cast<BITMAPINFOHEADER *>(data);
          int width = bih->biWidth;
          int height = std::abs(bih->biHeight);
          if (width > 0 && height > 0) {
            const uchar *bits = static_cast<const uchar *>(data) + bih->biSize;
            if (bih->biBitCount == 32) {
              QImage dib(width, height, QImage::Format_ARGB32);
              for (int y = 0; y < height; ++y) {
                int srcY = (bih->biHeight > 0) ? (height - 1 - y) : y;
                std::memcpy(dib.scanLine(y), bits + srcY * width * 4, width * 4);
              }
              image = dib;
            }
          }
          GlobalUnlock(hData);
        }
      }
    }

    CloseClipboard();
  }

  if (image.isNull()) {
    error = QStringLiteral("Clipboard does not contain a supported image format");
    return false;
  }

  return true;
}

} // namespace platform
