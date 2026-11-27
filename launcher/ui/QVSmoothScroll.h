// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QHash>
#include <QObject>
#include <QPointer>

class QScrollBar;
class QVariantAnimation;

/// Application-wide smooth scrolling for mouse wheels: each notch moves the same distance Qt would, but eased over
/// a short animation; further notches extend the target. Trackpads (pixel deltas), zoom gestures and text editors
/// keep their native behaviour, and the wheel still passes to the parent at the end of a list.
class QVSmoothScroll : public QObject {
    Q_OBJECT

   public:
    using QObject::QObject;

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

   private:
    struct Scroll {
        QPointer<QVariantAnimation> animation;
        qreal target = 0;
    };
    QHash<QScrollBar*, Scroll> m_scrolls;
};
