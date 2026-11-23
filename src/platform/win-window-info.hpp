/** @fileoverview Windows window enumeration and frame boundary detection. */
#pragma once

#include "capture.hpp"
#include <QVector>

namespace platform {

QVector<WindowTarget> winEnumerateWindows(const MonitorInfo &monitor);

} // namespace platform
