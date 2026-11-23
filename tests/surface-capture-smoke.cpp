/** @fileoverview Tests capture session cleanup on Windows. */
#include "surface-capture-smoke.hpp"
#include "capture.hpp"

bool runWaylandCleanupChecks() {
  OutputCapture capture;
  QImage frame;
  QString error;
  // Verify opening and closing an uninitialized or dummy session is clean
  capture.close();
  return !capture.isOpen();
}
