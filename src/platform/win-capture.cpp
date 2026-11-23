/** @fileoverview Windows screen capture implementation using DXGI and GDI. */
#include "win-capture.hpp"
#include "startup-timing.hpp"

#include <QGuiApplication>
#include <QScreen>
#include <QCursor>
#include <QDebug>

#include <windows.h>
#include <shellscalingapi.h>

#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "shcore.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "dxgi.lib")

using Microsoft::WRL::ComPtr;

namespace platform {

namespace {

HMONITOR getFocusedMonitorHandle() {
  POINT pt;
  if (GetCursorPos(&pt)) {
    HMONITOR hMon = MonitorFromPoint(pt, MONITOR_DEFAULTTONEAREST);
    if (hMon)
      return hMon;
  }
  HWND fg = GetForegroundWindow();
  if (fg) {
    HMONITOR hMon = MonitorFromWindow(fg, MONITOR_DEFAULTTONEAREST);
    if (hMon)
      return hMon;
  }
  return MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY);
}

qreal getMonitorDpiScale(HMONITOR hMon) {
  UINT dpiX = 96;
  UINT dpiY = 96;
  typedef HRESULT(WINAPI * GetDpiForMonitorProc)(HMONITOR, MONITOR_DPI_TYPE, UINT *, UINT *);
  static auto getDpi = reinterpret_cast<GetDpiForMonitorProc>(
      GetProcAddress(GetModuleHandleW(L"shcore.dll"), "GetDpiForMonitor"));
  if (getDpi && SUCCEEDED(getDpi(hMon, MDT_EFFECTIVE_DPI, &dpiX, &dpiY))) {
    return static_cast<qreal>(dpiX) / 96.0;
  }
  HDC hdc = GetDC(NULL);
  if (hdc) {
    dpiX = GetDeviceCaps(hdc, LOGPIXELSX);
    ReleaseDC(NULL, hdc);
    return static_cast<qreal>(dpiX) / 96.0;
  }
  return 1.0;
}

bool captureWithGdi(int physicalX, int physicalY, int physicalW, int physicalH, QImage &image, QString &error) {
  HDC hdcScreen = GetDC(NULL);
  if (!hdcScreen) {
    error = QStringLiteral("Could not acquire desktop device context");
    return false;
  }

  HDC hdcMem = CreateCompatibleDC(hdcScreen);
  if (!hdcMem) {
    ReleaseDC(NULL, hdcScreen);
    error = QStringLiteral("Could not create compatible device context");
    return false;
  }

  BITMAPINFO bmi{};
  bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bmi.bmiHeader.biWidth = physicalW;
  bmi.bmiHeader.biHeight = -physicalH; // top-down
  bmi.bmiHeader.biPlanes = 1;
  bmi.bmiHeader.biBitCount = 32;
  bmi.bmiHeader.biCompression = BI_RGB;

  void *bits = nullptr;
  HBITMAP hbm = CreateDIBSection(hdcScreen, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
  if (!hbm || !bits) {
    DeleteDC(hdcMem);
    ReleaseDC(NULL, hdcScreen);
    error = QStringLiteral("Could not allocate DIB section for capture");
    return false;
  }

  HGDIOBJ oldBm = SelectObject(hdcMem, hbm);
  BOOL success = BitBlt(hdcMem, 0, 0, physicalW, physicalH, hdcScreen, physicalX, physicalY, SRCCOPY | CAPTUREBLT);
  SelectObject(hdcMem, oldBm);

  if (success) {
    QImage captured(static_cast<const uchar *>(bits), physicalW, physicalH, physicalW * 4, QImage::Format_ARGB32_Premultiplied);
    image = captured.copy();
    image.setDevicePixelRatio(1.0);
  } else {
    error = QStringLiteral("GDI BitBlt failed with error %1").arg(GetLastError());
  }

  DeleteObject(hbm);
  DeleteDC(hdcMem);
  ReleaseDC(NULL, hdcScreen);
  return success;
}

} // namespace

bool winProbeFocusedMonitor(MonitorInfo &monitor, QString &error, int timeoutMs) {
  Q_UNUSED(timeoutMs);
  HMONITOR hMon = getFocusedMonitorHandle();
  if (!hMon) {
    error = QStringLiteral("Could not determine focused monitor");
    return false;
  }

  MONITORINFOEXW mi{};
  mi.cbSize = sizeof(MONITORINFOEXW);
  if (!GetMonitorInfoW(hMon, &mi)) {
    error = QStringLiteral("Could not query monitor information");
    return false;
  }

  qreal scale = getMonitorDpiScale(hMon);
  if (scale <= 0.01)
    scale = 1.0;

  monitor.name = QString::fromWCharArray(mi.szDevice);
  int physW = mi.rcMonitor.right - mi.rcMonitor.left;
  int physH = mi.rcMonitor.bottom - mi.rcMonitor.top;
  monitor.pixelSize = QSize(physW, physH);
  monitor.scale = scale;
  monitor.workspaceId = 1;

  // Find matching QScreen to match Qt's logical coordinates
  QScreen *matchedScreen = nullptr;
  for (QScreen *s : QGuiApplication::screens()) {
    if (s->name() == monitor.name ||
        s->geometry().contains(QCursor::pos())) {
      matchedScreen = s;
      break;
    }
  }

  if (matchedScreen) {
    monitor.geometry = matchedScreen->geometry();
  } else {
    monitor.geometry = QRect(
        qRound(mi.rcMonitor.left / scale),
        qRound(mi.rcMonitor.top / scale),
        qRound(physW / scale),
        qRound(physH / scale));
  }

  return true;
}

bool winCaptureScreen(const QRect &logicalGeometry, qreal scale, QImage &image, QString &error) {
  int physX = qRound(logicalGeometry.x() * scale);
  int physY = qRound(logicalGeometry.y() * scale);
  int physW = qRound(logicalGeometry.width() * scale);
  int physH = qRound(logicalGeometry.height() * scale);

  return captureWithGdi(physX, physY, physW, physH, image, error);
}

bool winCaptureMonitor(const MonitorInfo &monitor, QImage &image, QString &error) {
  HMONITOR hMon = getFocusedMonitorHandle();
  MONITORINFOEXW mi{};
  mi.cbSize = sizeof(MONITORINFOEXW);

  // If we have a named monitor, attempt to match it
  if (!monitor.name.isEmpty()) {
    struct FindContext {
      QString targetName;
      MONITORINFOEXW result;
      bool found = false;
    } ctx;
    ctx.targetName = monitor.name;

    EnumDisplayMonitors(NULL, NULL, [](HMONITOR hM, HDC, LPRECT, LPARAM data) -> BOOL {
      auto *c = reinterpret_cast<FindContext *>(data);
      MONITORINFOEXW info{};
      info.cbSize = sizeof(MONITORINFOEXW);
      if (GetMonitorInfoW(hM, &info)) {
        if (QString::fromWCharArray(info.szDevice) == c->targetName) {
          c->result = info;
          c->found = true;
          return FALSE;
        }
      }
      return TRUE;
    }, reinterpret_cast<LPARAM>(&ctx));

    if (ctx.found) {
      mi = ctx.result;
    } else {
      GetMonitorInfoW(hMon, &mi);
    }
  } else {
    GetMonitorInfoW(hMon, &mi);
  }

  int physX = mi.rcMonitor.left;
  int physY = mi.rcMonitor.top;
  int physW = mi.rcMonitor.right - mi.rcMonitor.left;
  int physH = mi.rcMonitor.bottom - mi.rcMonitor.top;

  return captureWithGdi(physX, physY, physW, physH, image, error);
}

struct WinOutputCapture::Impl {
  MonitorInfo monitor;
  bool open = false;
  bool stopped = false;
  QSize announcedSize;
};

WinOutputCapture::WinOutputCapture() : impl_(std::make_unique<Impl>()) {}
WinOutputCapture::~WinOutputCapture() { close(); }

bool WinOutputCapture::open(const QString &outputName, QString &error) {
  close();
  impl_->monitor.name = outputName;
  if (!winProbeFocusedMonitor(impl_->monitor, error)) {
    return false;
  }
  impl_->announcedSize = impl_->monitor.pixelSize;
  impl_->open = true;
  impl_->stopped = false;
  return true;
}

bool WinOutputCapture::grab(QImage &image, QString &error, int timeoutMs) {
  Q_UNUSED(timeoutMs);
  if (!impl_->open || impl_->stopped) {
    error = QStringLiteral("Capture session is not open");
    return false;
  }
  return winCaptureMonitor(impl_->monitor, image, error);
}

bool WinOutputCapture::isOpen() const { return impl_->open; }
bool WinOutputCapture::sessionStopped() const { return impl_->stopped; }
QSize WinOutputCapture::bufferSize() const { return impl_->announcedSize; }

void WinOutputCapture::close() {
  if (impl_) {
    impl_->open = false;
    impl_->stopped = true;
  }
}

} // namespace platform
