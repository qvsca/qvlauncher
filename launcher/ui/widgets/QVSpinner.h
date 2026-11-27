// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QElapsedTimer>
#include <QIcon>
#include <QImage>
#include <QTimer>
#include <QWidget>

/// Small rotating arc for work in progress; only animates while visible (and motion is allowed).
class QVSpinner : public QWidget {
    Q_OBJECT

   public:
    explicit QVSpinner(QWidget* parent = nullptr);
    QSize sizeHint() const override { return { 18, 18 }; }

   protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

   private:
    QTimer m_timer;
    QElapsedTimer m_clock;
};

/// Brief message shown at the top of a window: confirmations and errors that need no decision.
class QVToast : public QWidget {
    Q_OBJECT

   public:
    explicit QVToast(QWidget* window);
    /// replace the current message; error toasts stay a little longer
    void showMessage(const QString& text, bool error = false);

   protected:
    void paintEvent(QPaintEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    void place();
    void fadeTo(qreal level);

    QString m_text;
    bool m_error = false;
    qreal m_level = 0;
    QTimer m_hide;
    class QVariantAnimation* m_fade;
};

/// Ambient background: a few very faint light fields drifting slowly over the window surface.
/// Rendered small and scaled up, at ~12 fps, paused while hidden; static when motion is reduced.
class QVAmbient : public QWidget {
    Q_OBJECT

   public:
    explicit QVAmbient(QWidget* parent = nullptr);
    /// fade the effect in or out (the window surface stays)
    void setActive(bool active);

   protected:
    void paintEvent(QPaintEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    void updateTimer();
    bool m_watchingWindow = false;

    QTimer m_timer;
    QElapsedTimer m_clock;
    qreal m_strength = 0;
    bool m_active = false;
    class QVariantAnimation* m_fade;
};

/// A full-bleed cover: the selected instance's newest screenshot (or, without one, a soft aura of its icon), blurred
/// and veiled dark so text over it stays legible. Crossfades when the artwork changes.
class QVCover : public QWidget {
    Q_OBJECT

   public:
    explicit QVCover(QWidget* parent = nullptr);
    /// shot may be null; repeated calls with the same artwork are free
    void setArtwork(const QImage& shot, const QIcon& icon);
    /// render the picture in greys (the sign-in screen)
    void setMonochrome(bool monochrome);

   protected:
    void paintEvent(QPaintEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

   private:
    QImage render() const;

    QImage m_shot;
    QIcon m_icon;
    QImage m_plate;
    QImage m_previous;
    qreal m_mix = 1;
    bool m_monochrome = false;
    class QVariantAnimation* m_fade;
};
