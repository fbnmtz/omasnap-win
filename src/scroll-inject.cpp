/** @fileoverview Windows mouse wheel injection for scrolling capture. */
#include "scroll-inject.hpp"
#include "platform/win-system.hpp"

bool spawnScrollInjector(
    std::shared_ptr<std::atomic<bool>> stop,
    std::shared_ptr<stitch::CaptureHandshake> handshake, int parkX, int parkY,
    stitch::Axis axis, const QString &outputName, QString &error) {
  return platform::winSpawnScrollInjector(stop, handshake, parkX, parkY, axis, outputName, error);
}
