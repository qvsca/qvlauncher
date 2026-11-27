// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QImage>
#include <QPointer>
#include <QWidget>

class QVariantAnimation;

/// Two-second startup sequence drawn over the main window (no extra window):
/// the logo appears in the centre, travels into the title bar icon, and the backdrop dissolves to reveal the interface.
/// A click skips it. The overlay deletes itself when done.
class QVIntro : public QWidget {
    Q_OBJECT

   public:
    /// target: the widget the logo lands on (the title bar icon); it must show the same logo
    QVIntro(QWidget* window, QWidget* target);

   signals:
    /// the backdrop starts to dissolve; animate the interface in now
    void revealStarted();
    void finished();

   protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void showEvent(QShowEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    void setTime(qreal ms);

    QPointer<QWidget> m_target;
    QImage m_logo;
    QVariantAnimation* m_timeline;
    qreal m_time = 0;
    bool m_revealed = false;
};
