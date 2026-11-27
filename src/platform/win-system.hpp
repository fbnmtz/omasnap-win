/** @fileoverview Windows system integration: runtime directories, injection, notifications, IPC. */
#pragma once

#include "stitch.hpp"
#include "auto-capture.hpp"
#include <QString>
#include <memory>
#include <atomic>
#include <functional>

class QWidget;

namespace platform {

QString winSecureRuntimeDirectory();
bool winEnsurePrivateDirectory(const QString &path);

bool winSpawnScrollInjector(
    std::shared_ptr<std::atomic<bool>> stop,
    std::shared_ptr<stitch::CaptureHandshake> handshake, int parkX, int parkY,
    stitch::Axis axis, const QString &outputName, QString &error);

bool winDismissActiveOverlay();

void winSendNotification(const QString &title, const QString &message, const QString &imagePath = {});

} // namespace platform
