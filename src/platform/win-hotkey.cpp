/** @fileoverview Global hotkey manager implementation using RegisterHotKey. */
#include "win-hotkey.hpp"

#include <QCoreApplication>
#include <windows.h>

namespace platform {

namespace {
constexpr int kHotkeyIdSmart = 1001;
constexpr int kHotkeyIdRegion = 1002;
constexpr int kHotkeyIdWindow = 1003;
constexpr int kHotkeyIdFullscreen = 1004;
} // namespace

WinGlobalHotkeyManager::WinGlobalHotkeyManager(QObject *parent) : QObject(parent) {
  QCoreApplication::instance()->installNativeEventFilter(this);
}

WinGlobalHotkeyManager::~WinGlobalHotkeyManager() {
  unregisterHotkeys();
  if (QCoreApplication::instance())
    QCoreApplication::instance()->removeNativeEventFilter(this);
}

bool WinGlobalHotkeyManager::registerHotkeys() {
  if (registered_)
    return true;

  // PrintScreen -> Smart Capture
  RegisterHotKey(NULL, kHotkeyIdSmart, MOD_NOREPEAT, VK_SNAPSHOT);

  // Ctrl + Shift + S -> Region Capture
  RegisterHotKey(NULL, kHotkeyIdRegion, MOD_CONTROL | MOD_SHIFT | MOD_NOREPEAT, 'S');

  // Alt + PrintScreen -> Window Capture
  RegisterHotKey(NULL, kHotkeyIdWindow, MOD_ALT | MOD_NOREPEAT, VK_SNAPSHOT);

  // Shift + PrintScreen -> Fullscreen Capture
  RegisterHotKey(NULL, kHotkeyIdFullscreen, MOD_SHIFT | MOD_NOREPEAT, VK_SNAPSHOT);

  registered_ = true;
  return true;
}

void WinGlobalHotkeyManager::unregisterHotkeys() {
  if (!registered_)
    return;

  UnregisterHotKey(NULL, kHotkeyIdSmart);
  UnregisterHotKey(NULL, kHotkeyIdRegion);
  UnregisterHotKey(NULL, kHotkeyIdWindow);
  UnregisterHotKey(NULL, kHotkeyIdFullscreen);

  registered_ = false;
}

bool WinGlobalHotkeyManager::nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) {
  Q_UNUSED(eventType);
  Q_UNUSED(result);
  auto *msg = static_cast<MSG *>(message);
  if (msg && msg->message == WM_HOTKEY) {
    int id = static_cast<int>(msg->wParam);
    if (callback_) {
      switch (id) {
      case kHotkeyIdSmart:
        callback_(HotkeyAction::Smart);
        return true;
      case kHotkeyIdRegion:
        callback_(HotkeyAction::Region);
        return true;
      case kHotkeyIdWindow:
        callback_(HotkeyAction::Window);
        return true;
      case kHotkeyIdFullscreen:
        callback_(HotkeyAction::Fullscreen);
        return true;
      default:
        break;
      }
    }
  }
  return false;
}

} // namespace platform
