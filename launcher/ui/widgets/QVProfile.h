// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QPixmap>
#include <QWidget>

class QComboBox;
class QGridLayout;
class QLabel;
class QVCover;

/// a front view of a Minecraft skin (head with hat layer, body, arms, legs), `scale` screen pixels per skin pixel;
/// without a readable skin, a grey silhouette of the same shape
QPixmap qvSkinFigure(const QByteArray& skinPng, int scale, qreal dpr);

/// a pixmap clipped to a circle, antialiased
QPixmap qvRoundPixmap(const QPixmap& source, int side, qreal dpr);

/// The profile screen: a small navigation card beside cards for the account, the account list, play statistics and
/// the skin. Everything shown is read from the account list and the instances; actions go through the signals.
class QVProfilePage : public QWidget {
    Q_OBJECT

   public:
    explicit QVProfilePage(QWidget* parent = nullptr);

   signals:
    /// open a page of the settings (by page id)
    void openSettings(const QString& pageId);
    void manageSkins();

   protected:
    void showEvent(QShowEvent* event) override
    {
        refresh();  // play time changes while games run
        QWidget::showEvent(event);
    }

   private:
    void refresh();

    QLabel* m_name;
    QLabel* m_type;
    QLabel* m_uuid;
    QLabel* m_accountCount;
    QComboBox* m_accounts;
    QLabel* m_playTime;
    QLabel* m_favourite;
    QLabel* m_instanceCount;
    QLabel* m_skin;
};

/// The sign-in screen, laid over the whole window: the wordmark and the Microsoft sign-in on the left, a grey,
/// blurred screenshot on the right. Closes itself once an account was added, or with its close button.
class QVSignIn : public QWidget {
    Q_OBJECT

   public:
    explicit QVSignIn(QWidget* window);
    /// show over the window, with this picture on the right (may be null)
    void present(const QImage& shot);

   signals:
    void signedIn();

   protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

   private:
    QVCover* m_cover;
    QWidget* m_close;
};
