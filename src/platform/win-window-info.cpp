/** @fileoverview Enumerates visible windows using Win32 and DWM. */
#include "win-window-info.hpp"

#include <QFileInfo>
#include <QDebug>

#include <windows.h>
#include <dwmapi.h>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "user32.lib")

namespace platform {

namespace {

struct EnumContext {
  const MonitorInfo *monitor = nullptr;
  int monitorPhysLeft = 0;
  int monitorPhysTop = 0;
  int monitorPhysRight = 0;
  int monitorPhysBottom = 0;
  DWORD currentPid = 0;
  HWND shellWindow = NULL;
  QVector<WindowTarget> windows;
};

BOOL CALLBACK enumWindowsProc(HWND hwnd, LPARAM lParam) {
  auto *ctx = reinterpret_cast<EnumContext *>(lParam);

  if (!IsWindowVisible(hwnd) || IsIconic(hwnd) || hwnd == ctx->shellWindow)
    return TRUE;

  DWORD pid = 0;
  GetWindowThreadProcessId(hwnd, &pid);
  if (pid == 0 || pid == ctx->currentPid)
    return TRUE;

  // Check if window is cloaked (e.g. on another virtual desktop or suspended UWP app)
  int cloaked = 0;
  if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_CLOAKED, &cloaked, sizeof(cloaked))) && cloaked)
    return TRUE;

  // Retrieve true extended frame bounds (without invisible drop shadows)
  RECT frame{};
  if (FAILED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &frame, sizeof(frame)))) {
    if (!GetWindowRect(hwnd, &frame))
      return TRUE;
  }

  int width = frame.right - frame.left;
  int height = frame.bottom - frame.top;
  if (width < 32 || height < 32)
    return TRUE;

  // Check if window intersects the target monitor
  if (frame.right <= ctx->monitorPhysLeft || frame.left >= ctx->monitorPhysRight ||
      frame.bottom <= ctx->monitorPhysTop || frame.top >= ctx->monitorPhysBottom) {
    return TRUE;
  }

  // Window title
  wchar_t titleBuf[512]{};
  GetWindowTextW(hwnd, titleBuf, static_cast<int>(std::size(titleBuf)));
  QString title = QString::fromWCharArray(titleBuf).trimmed();

  // Application executable name
  QString appClass;
  HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
  if (hProc) {
    wchar_t pathBuf[MAX_PATH]{};
    DWORD pathLen = static_cast<DWORD>(std::size(pathBuf));
    if (QueryFullProcessImageNameW(hProc, 0, pathBuf, &pathLen)) {
      appClass = QFileInfo(QString::fromWCharArray(pathBuf)).fileName();
    }
    CloseHandle(hProc);
  }

  if (appClass.isEmpty()) {
    wchar_t classBuf[256]{};
    GetClassNameW(hwnd, classBuf, static_cast<int>(std::size(classBuf)));
    appClass = QString::fromWCharArray(classBuf);
  }

  // Convert to monitor-local logical preview coordinates
  qreal scale = ctx->monitor->scale > 0.01 ? ctx->monitor->scale : 1.0;
  int localX = qRound((frame.left - ctx->monitorPhysLeft) / scale);
  int localY = qRound((frame.top - ctx->monitorPhysTop) / scale);
  int localW = qRound(width / scale);
  int localH = qRound(height / scale);

  WindowTarget target;
  target.rect = QRect(localX, localY, localW, localH);
  target.title = title;
  target.appClass = appClass;
  target.stableId = QStringLiteral("win_%1").arg(reinterpret_cast<quintptr>(hwnd), 0, 16);

  ctx->windows.push_back(target);
  return TRUE;
}

} // namespace

QVector<WindowTarget> winEnumerateWindows(const MonitorInfo &monitor) {
  EnumContext ctx;
  ctx.monitor = &monitor;
  ctx.currentPid = GetCurrentProcessId();
  ctx.shellWindow = GetShellWindow();

  qreal scale = monitor.scale > 0.01 ? monitor.scale : 1.0;
  ctx.monitorPhysLeft = qRound(monitor.geometry.x() * scale);
  ctx.monitorPhysTop = qRound(monitor.geometry.y() * scale);
  ctx.monitorPhysRight = ctx.monitorPhysLeft + monitor.pixelSize.width();
  ctx.monitorPhysBottom = ctx.monitorPhysTop + monitor.pixelSize.height();

  EnumWindows(enumWindowsProc, reinterpret_cast<LPARAM>(&ctx));
  return ctx.windows;
}

} // namespace platform
