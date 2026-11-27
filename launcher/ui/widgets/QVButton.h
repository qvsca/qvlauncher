// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QAbstractButton>
#include <QPointer>

class QAction;
class QMenu;
class QVariantAnimation;

/// Custom-painted button with animated hover, press and active states.
///  - Rail:     round icon-only navigation item of the side rail, with an active state
///  - Icon:     round icon-only button (hero actions)
///  - Minimize / Close: title bar controls, drawn as hairline glyphs
class QVButton : public QAbstractButton {
    Q_OBJECT

   public:
    enum class Kind { Rail, Icon, Minimize, Close };

    explicit QVButton(Kind kind, QWidget* parent = nullptr);

    /// mirror a QAction (icon, tooltip, enabled, visible) and trigger it on click; actions with a menu pop it up
    void setAction(QAction* action);
    /// pop this menu up on click (for actions without one)
    void setMenu(QMenu* menu);

    QSize sizeHint() const override;

   protected:
    void paintEvent(QPaintEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;
    void changeEvent(QEvent* event) override;

   private:
    void animate(QVariantAnimation* animation, qreal target, int duration);
    void syncFromAction();
    void popupMenu();

    Kind m_kind;
    QPointer<QAction> m_action;
    QPointer<QMenu> m_menu;
    qreal m_hover = 0;
    qreal m_press = 0;
    qreal m_active = 0;
    QVariantAnimation* m_hoverAnim;
    QVariantAnimation* m_pressAnim;
    QVariantAnimation* m_activeAnim;
};
