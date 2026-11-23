/** @fileoverview Overlay and Pin window configuration implementation. */
#include "win-overlay.hpp"

#include <QWidget>
#include <windows.h>

#ifndef WDA_EXCLUDEFROMCAPTURE
#define WDA_EXCLUDEFROMCAPTURE 0x00000011
#endif

namespace platform {

void winConfigureOverlayWindow(QWidget *widget) {
  if (!widget)
    return;

  widget->setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
  widget->setAttribute(Qt::WA_TranslucentBackground);
  widget->setAttribute(Qt::WA_NoSystemBackground);

  HWND hwnd = reinterpret_cast<HWND>(widget->winId());
  if (hwnd) {
    LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    exStyle |= WS_EX_TOPMOST | WS_EX_TOOLWINDOW;
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, exStyle);
    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
  }
}

void winConfigurePinWindow(QWidget *widget) {
  if (!widget)
    return;

  widget->setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
  widget->setAttribute(Qt::WA_TranslucentBackground);
  widget->setAttribute(Qt::WA_ShowWithoutActivating);

  HWND hwnd = reinterpret_cast<HWND>(widget->winId());
  if (hwnd) {
    LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    exStyle |= WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE;
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, exStyle);
    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_FRAMECHANGED);
  }

  winSetExcludeFromCapture(widget, true);
}

void winSetExcludeFromCapture(QWidget *widget, bool exclude) {
  if (!widget)
    return;
  HWND hwnd = reinterpret_cast<HWND>(widget->winId());
  if (hwnd) {
    SetWindowDisplayAffinity(hwnd, exclude ? WDA_EXCLUDEFROMCAPTURE : WDA_NONE);
  }
}

} // namespace platform
