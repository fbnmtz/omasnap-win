/** @fileoverview Routes dismissal signals to the active overlay. */
#pragma once

#include <QObject>
#include <QString>

class QLocalServer;
class QWidget;

class OverlayDismissal final : public QObject {
  Q_OBJECT
public:
  explicit OverlayDismissal(QWidget &overlay);
  ~OverlayDismissal() override;

  bool eventFilter(QObject *watched, QEvent *event) override;

private:
  void listen();
  void stop();

  QWidget &overlay_;
  QLocalServer *server_ = nullptr;
};

[[nodiscard]] bool dismissActiveOverlay();
