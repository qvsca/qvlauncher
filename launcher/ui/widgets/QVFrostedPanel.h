// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QElapsedTimer>
#include <QFrame>
#include <QImage>
#include <QPointer>
#include <QTimer>

/// A panel floating over content: a blurred copy of what lies beneath it, tinted with the surface colour and
/// finished with a hairline. The copy refreshes (throttled) whenever the content repaints.
class QVFrostedPanel : public QFrame {
    Q_OBJECT

   public:
    explicit QVFrostedPanel(QWidget* parent = nullptr);

    /// the widget whose pixels lie behind this panel
    void setBackdropSource(QWidget* source);

    /// a hairline progress bar along the bottom edge: 0..1 fills it, a negative value sweeps (unknown total);
    /// call clearProgress() to remove it
    void setProgress(qreal value);
    void clearProgress();

   protected:
    void paintEvent(QPaintEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;
    void moveEvent(QMoveEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    void showEvent(QShowEvent* event) override;

   private:
    void refreshBackdrop();

    QPointer<QWidget> m_source;
    QImage m_backdrop;
    QRect m_backdropRect;  // where the backdrop sits, in panel coordinates
    QTimer m_refresh;
    bool m_grabbing = false;

    bool m_showProgress = false;
    qreal m_progress = 0;  // eased displayed value; negative = indeterminate
    class QVariantAnimation* m_progressAnim = nullptr;
    QTimer m_sweep;
    QElapsedTimer m_sweepClock;
};
