/** @fileoverview Overlay and Pin window configuration for Windows. */
#pragma once

class QWidget;

namespace platform {

void winConfigureOverlayWindow(QWidget *widget);
void winConfigurePinWindow(QWidget *widget);
void winSetExcludeFromCapture(QWidget *widget, bool exclude = true);

} // namespace platform
