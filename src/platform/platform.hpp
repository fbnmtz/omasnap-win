/** @fileoverview Platform Abstraction Layer definitions for omasnap. */
#pragma once

#include <QString>
#include <QRect>
#include <QSize>
#include <QImage>
#include <QVector>
#include <memory>
#include <functional>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

struct MonitorInfo;
struct WindowTarget;
struct CaptureData;

namespace platform {

// Monitor & window discovery
bool probeFocusedMonitor(MonitorInfo &monitor, QString &error, int timeoutMs = 1000);
bool captureMonitorPixels(const MonitorInfo &monitor, CaptureData &capture, bool includeWindows, QString &error);
QVector<WindowTarget> enumerateWindows(const MonitorInfo &monitor);

// Window capture and continuous frames
bool captureScreen(const QRect &geometry, qreal scale, QImage &image, QString &error);

// Clipboard
bool copyImageToClipboard(const QImage &image, QString &error);
bool copyTextToClipboard(const QString &text, QString &error);
bool loadClipboardImage(QImage &image, QString &error, qint64 maxBytes = 256 * 1024 * 1024);

// Overlay & window attributes
void configureOverlayWindow(class QWidget *widget);
void configurePinWindow(class QWidget *widget);
void setExcludeFromCapture(class QWidget *widget, bool exclude = true);

// Runtime & filesystem
QString secureRuntimeDirectory();
bool ensurePrivateDirectory(const QString &path);

// Notifications
void sendNotification(const QString &title, const QString &message, const QString &imagePath = {});

// Text recognition (OCR)
QString recognizeText(const QImage &image, QString &error);

} // namespace platform
