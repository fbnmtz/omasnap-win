/** @fileoverview Global hotkey listener for Windows. */
#pragma once

#include <QObject>
#include <QAbstractNativeEventFilter>
#include <functional>

namespace platform {

enum class HotkeyAction {
  Smart,
  Region,
  Window,
  Fullscreen,
  Scroll
};

class WinGlobalHotkeyManager : public QObject, public QAbstractNativeEventFilter {
  Q_OBJECT
public:
  explicit WinGlobalHotkeyManager(QObject *parent = nullptr);
  ~WinGlobalHotkeyManager() override;

  bool registerHotkeys();
  void unregisterHotkeys();

  void setCallback(std::function<void(HotkeyAction)> callback) {
    callback_ = std::move(callback);
  }

  bool nativeEventFilter(const QByteArray &eventType, void *message, qintptr *result) override;

private:
  std::function<void(HotkeyAction)> callback_;
  bool registered_ = false;
};

} // namespace platform
