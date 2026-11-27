// SPDX-License-Identifier: GPL-3.0-only
#include "QVProfile.h"

#include <QComboBox>
#include <QEvent>
#include <QFrame>
#include <QGridLayout>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPushButton>
#include <QShortcut>
#include <QResizeEvent>
#include <QToolButton>
#include <QVBoxLayout>

#include "Application.h"
#include "BuildConfig.h"
#include "InstanceList.h"
#include "MMCTime.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/auth/AccountList.h"
#include "ui/dialogs/MSALoginDialog.h"
#include "ui/widgets/QVButton.h"
#include "ui/widgets/QVSpinner.h"

QPixmap qvSkinFigure(const QByteArray& skinPng, int scale, qreal dpr)
{
    // the figure is 16 x 32 skin pixels: arms either side of the body, legs below, the head on top
    QImage figure(16, 32, QImage::Format_ARGB32_Premultiplied);
    figure.fill(Qt::transparent);
    QImage skin = QImage::fromData(skinPng, "PNG");
    {
        QPainter p(&figure);
        if (skin.width() == 64 && (skin.height() == 64 || skin.height() == 32)) {
            const bool modern = skin.height() == 64;  // 64 x 32 skins mirror the right limbs for the left ones
            p.drawImage(QPoint(4, 0), skin.copy(8, 8, 8, 8));     // head
            p.drawImage(QPoint(4, 0), skin.copy(40, 8, 8, 8));    // hat layer
            p.drawImage(QPoint(4, 8), skin.copy(20, 20, 8, 12));  // body
            p.drawImage(QPoint(0, 8), skin.copy(44, 20, 4, 12));  // right arm
            p.drawImage(QPoint(4, 20), skin.copy(4, 20, 4, 12));  // right leg
            p.drawImage(QPoint(12, 8), modern ? skin.copy(36, 52, 4, 12) : skin.copy(44, 20, 4, 12).mirrored(true, false));
            p.drawImage(QPoint(8, 20), modern ? skin.copy(20, 52, 4, 12) : skin.copy(4, 20, 4, 12).mirrored(true, false));
        } else {
            // no skin (or an unreadable one): a grey silhouette, shaded like the default skin's layout
            p.fillRect(4, 0, 8, 8, QColor(0x8a, 0x8a, 0x90));
            p.fillRect(4, 8, 8, 12, QColor(0x6e, 0x6e, 0x75));
            p.fillRect(0, 8, 4, 12, QColor(0x7c, 0x7c, 0x82));
            p.fillRect(12, 8, 4, 12, QColor(0x7c, 0x7c, 0x82));
            p.fillRect(4, 20, 8, 12, QColor(0x55, 0x55, 0x5b));
        }
    }
    QPixmap out = QPixmap::fromImage(figure.scaled(QSize(16, 32) * qRound(scale * dpr), Qt::IgnoreAspectRatio, Qt::FastTransformation));
    out.setDevicePixelRatio(qRound(scale * dpr) / qreal(scale));
    return out;
}

QPixmap qvRoundPixmap(const QPixmap& source, int side, qreal dpr)
{
    QPixmap out(QSize(side, side) * dpr);
    out.setDevicePixelRatio(dpr);
    out.fill(Qt::transparent);
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    QPainterPath circle;
    circle.addEllipse(QRectF(0, 0, side, side));
    p.setClipPath(circle);
    p.drawPixmap(QRect(0, 0, side, side), source);  // nearest neighbour: skin faces are pixel art
    return out;
}

namespace {
QLabel* label(const QString& text, const char* objectName, QWidget* parent)
{
    auto* l = new QLabel(text, parent);
    l->setObjectName(QLatin1String(objectName));
    return l;
}

/// a flat card with an uppercase title and a faint subtitle; the returned layout continues below them
QVBoxLayout* card(QWidget* parent, const QString& title, const QString& subtitle, QFrame** out, int gap = 22)
{
    auto* frame = new QFrame(parent);
    frame->setObjectName(QStringLiteral("qvCard"));
    auto* layout = new QVBoxLayout(frame);
    layout->setContentsMargins(20, 18, 20, 20);
    layout->setSpacing(0);
    layout->addWidget(label(title.toUpper(), "qvCardTitle", frame));
    if (!subtitle.isEmpty()) {
        layout->addSpacing(3);
        auto* sub = label(subtitle, "qvCardSub", frame);
        sub->setWordWrap(true);
        layout->addWidget(sub);
    }
    layout->addSpacing(gap);
    if (out) {
        *out = frame;
    }
    return layout;
}

/// "key    value" rows inside a card
QLabel* row(QGridLayout* grid, const QString& key)
{
    const int at = grid->rowCount();
    auto* parent = grid->parentWidget();
    grid->addWidget(label(key, "qvCardKey", parent), at, 0);
    auto* value = label(QString(), "qvCardValue", parent);
    value->setTextInteractionFlags(Qt::TextSelectableByMouse);
    grid->addWidget(value, at, 1);
    return value;
}

QGridLayout* rows(QVBoxLayout* card)
{
    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(28);
    grid->setVerticalSpacing(11);
    grid->setColumnStretch(1, 1);
    card->addLayout(grid);
    card->addStretch(1);  // rows stay under the title when the card is taller than they are
    return grid;
}
}  // namespace

QVProfilePage::QVProfilePage(QWidget* parent) : QWidget(parent)
{
    auto* grid = new QGridLayout(this);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setSpacing(12);

    // navigation card
    QFrame* nav = nullptr;
    auto* navLayout = card(this, tr("Profile"), QString(), &nav, 12);
    auto link = [nav, navLayout](const QString& text, bool active = false) {
        auto* button = new QToolButton(nav);
        button->setObjectName(QStringLiteral("qvSubNav"));
        button->setText(text);
        button->setProperty("qvActive", active);
        button->setCursor(Qt::PointingHandCursor);
        navLayout->addWidget(button, 0, Qt::AlignLeft);
        navLayout->addSpacing(2);
        return button;
    };
    link(tr("Overview"), true);
    connect(link(tr("Accounts")), &QToolButton::clicked, this, [this] { emit openSettings("accounts"); });
    connect(link(tr("Skins")), &QToolButton::clicked, this, &QVProfilePage::manageSkins);
    navLayout->addSpacing(18);
    navLayout->addWidget(label(tr("LAUNCHER"), "qvCardTitle", nav));
    navLayout->addSpacing(12);
    const QList<QPair<QString, QString>> pages = { { tr("General"), "launcher-settings" },
                                                   { tr("Minecraft"), "minecraft-settings" },
                                                   { tr("Java"), "java-settings" },
                                                   { tr("Appearance"), "appearance-settings" } };
    for (const auto& [text, id] : pages) {
        connect(link(text), &QToolButton::clicked, this, [this, id = id] { emit openSettings(id); });
    }
    nav->setFixedWidth(158);
    grid->addWidget(nav, 0, 0, 2, 1, Qt::AlignTop);

    // the account
    QFrame* data = nullptr;
    auto* dataRows = rows(card(this, tr("Your data"), tr("Information about the account"), &data));
    m_name = row(dataRows, tr("Name"));
    m_type = row(dataRows, tr("Type"));
    m_uuid = row(dataRows, tr("UUID"));
    grid->addWidget(data, 0, 1);

    // the account list: how many, switch between them, manage them
    QFrame* accounts = nullptr;
    auto* accountsLayout = card(this, tr("Accounts"), tr("Accounts on this launcher"), &accounts, 14);
    m_accountCount = label(QString(), "qvCardBig", accounts);
    accountsLayout->addWidget(m_accountCount);
    accountsLayout->addSpacing(14);
    auto* switchRow = new QHBoxLayout;
    switchRow->setSpacing(8);
    m_accounts = new QComboBox(accounts);
    m_accounts->setAccessibleName(tr("Active account"));
    switchRow->addWidget(m_accounts, 1);
    auto* manage = new QPushButton(tr("Manage"), accounts);
    manage->setProperty("qvPrimary", true);
    manage->setProperty("qvSquare", true);
    manage->setCursor(Qt::PointingHandCursor);
    connect(manage, &QPushButton::clicked, this, [this] { emit openSettings("accounts"); });
    switchRow->addWidget(manage);
    accountsLayout->addLayout(switchRow);
    accountsLayout->addStretch(1);
    connect(m_accounts, &QComboBox::activated, this, [](int index) {
        auto* list = APPLICATION->accounts();
        if (index >= 0 && index < list->count()) {
            list->setDefaultAccount(list->at(index));
        }
    });
    grid->addWidget(accounts, 0, 2);

    // statistics, from the instances
    QFrame* stats = nullptr;
    auto* statsRows = rows(card(this, tr("Statistics"), tr("Your playing history"), &stats));
    m_playTime = row(statsRows, tr("Time in game"));
    m_favourite = row(statsRows, tr("Favourite instance"));
    m_instanceCount = row(statsRows, tr("Instances"));
    grid->addWidget(stats, 1, 1, 1, 2, Qt::AlignTop);

    // the skin, as others see it
    QFrame* skin = nullptr;
    auto* skinLayout = card(this, tr("Skin and cape"), tr("Change how you look on every server you join"), &skin);
    m_skin = new QLabel(skin);
    m_skin->setAlignment(Qt::AlignCenter);
    m_skin->setMinimumHeight(200);
    skinLayout->addWidget(m_skin, 1);
    skinLayout->addSpacing(18);
    auto* skinButtons = new QHBoxLayout;
    skinButtons->setSpacing(10);
    skinButtons->addStretch(1);
    auto* change = new QPushButton(tr("Change skin"), skin);
    change->setProperty("qvOutline", true);
    change->setCursor(Qt::PointingHandCursor);
    connect(change, &QPushButton::clicked, this, &QVProfilePage::manageSkins);
    skinButtons->addWidget(change);
    auto* allAccounts = new QPushButton(tr("Accounts"), skin);
    allAccounts->setProperty("qvOutline", true);
    allAccounts->setCursor(Qt::PointingHandCursor);
    connect(allAccounts, &QPushButton::clicked, this, [this] { emit openSettings("accounts"); });
    skinButtons->addWidget(allAccounts);
    skinButtons->addStretch(1);
    skinLayout->addLayout(skinButtons);
    grid->addWidget(skin, 0, 3, 2, 1);

    grid->setColumnStretch(1, 5);
    grid->setColumnStretch(2, 5);
    grid->setColumnStretch(3, 6);
    grid->setRowStretch(2, 1);

    auto* list = APPLICATION->accounts();
    connect(list, &AccountList::listChanged, this, &QVProfilePage::refresh);
    connect(list, &AccountList::defaultAccountChanged, this, &QVProfilePage::refresh);
    connect(APPLICATION->instances(), &InstanceList::dataChanged, this, &QVProfilePage::refresh);
    connect(APPLICATION->instances(), &InstanceList::rowsInserted, this, &QVProfilePage::refresh);
    connect(APPLICATION->instances(), &InstanceList::rowsRemoved, this, &QVProfilePage::refresh);
    refresh();
}

void QVProfilePage::refresh()
{
    auto* list = APPLICATION->accounts();
    const auto account = list->defaultAccount();
    m_name->setText(account ? account->profileName() : tr("Not signed in"));
    m_type->setText(!account ? QStringLiteral("—") : account->accountType() == AccountType::MSA ? tr("Microsoft") : tr("Offline"));
    const QString uuid = account ? account->profileId() : QString();
    m_uuid->setText(uuid.isEmpty() ? QStringLiteral("—") : uuid.left(8) + QStringLiteral("…") + uuid.right(4));
    m_uuid->setToolTip(uuid);

    m_accountCount->setText(list->count() == 1 ? tr("1 account") : tr("%1 accounts").arg(list->count()));
    {
        const QSignalBlocker block(m_accounts);
        m_accounts->clear();
        for (int i = 0; i < list->count(); ++i) {
            const auto entry = list->at(i);
            m_accounts->addItem(entry->profileName().isEmpty() ? entry->displayName() : entry->profileName());
            if (entry == account) {
                m_accounts->setCurrentIndex(i);
            }
        }
        m_accounts->setEnabled(list->count() > 1);
    }

    qint64 total = 0, best = -1;
    QString favourite;
    auto* instances = APPLICATION->instances();
    for (int i = 0; i < instances->count(); ++i) {
        const auto* instance = instances->at(i);
        total += instance->totalTimePlayed();
        if (instance->totalTimePlayed() > best) {
            best = instance->totalTimePlayed();
            favourite = instance->name();
        }
    }
    const bool noDays = APPLICATION->settings()->get("ShowGameTimeWithoutDays").toBool();
    m_playTime->setText(total > 0 ? Time::prettifyDuration(total, noDays) : tr("Not played yet"));
    m_favourite->setText(best > 0 ? favourite : QStringLiteral("—"));
    m_instanceCount->setText(QString::number(instances->count()));

    m_skin->setPixmap(qvSkinFigure(account ? account->accountData()->minecraftProfile.skin.data : QByteArray(), 6, devicePixelRatioF()));
}

// ------------------------------------------------------------------------------------------------------------- sign in

QVSignIn::QVSignIn(QWidget* window) : QWidget(window)
{
    setObjectName(QStringLiteral("qvSignIn"));
    setAttribute(Qt::WA_StyledBackground);
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    auto* panel = new QWidget(this);
    panel->setObjectName(QStringLiteral("qvSignInPanel"));
    panel->setAttribute(Qt::WA_StyledBackground);
    auto* form = new QVBoxLayout(panel);
    form->setContentsMargins(56, 40, 56, 40);
    form->setSpacing(0);
    form->addStretch(3);
    form->addWidget(label(BuildConfig.LAUNCHER_DISPLAYNAME.toUpper(), "qvWordmark", panel), 0, Qt::AlignHCenter);
    form->addSpacing(44);
    auto* intro = label(tr("Sign in with the Microsoft account that owns Minecraft to start playing."), "qvSignInText", panel);
    intro->setWordWrap(true);
    intro->setAlignment(Qt::AlignCenter);
    form->addWidget(intro);
    form->addSpacing(22);
    auto* signIn = new QPushButton(tr("Sign in with Microsoft"), panel);
    signIn->setProperty("qvPrimary", true);
    signIn->setProperty("qvSquare", true);
    signIn->setObjectName(QStringLiteral("qvSignInButton"));
    signIn->setCursor(Qt::PointingHandCursor);
    form->addWidget(signIn);
    form->addSpacing(16);
    auto* buy = label(tr("Don't own Minecraft yet? <a href=\"https://www.minecraft.net/store/minecraft-java-bedrock-edition-pc\">Get it here</a>"),
                      "qvSignInLink", panel);
    buy->setAlignment(Qt::AlignCenter);
    buy->setOpenExternalLinks(true);
    form->addWidget(buy);
    form->addStretch(4);
    layout->addWidget(panel, 9);

    m_cover = new QVCover(this);
    m_cover->setMonochrome(true);
    layout->addWidget(m_cover, 11);

    auto* close = new QVButton(QVButton::Kind::Close, this);
    close->setToolTip(tr("Close"));
    connect(close, &QAbstractButton::clicked, this, &QWidget::hide);
    m_close = close;
    auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), this, nullptr, nullptr, Qt::WidgetWithChildrenShortcut);
    connect(escape, &QShortcut::activated, this, &QWidget::hide);

    connect(signIn, &QPushButton::clicked, this, [this] {
        auto account = MSALoginDialog::newAccount(this->window());
        if (!account) {
            return;
        }
        auto* list = APPLICATION->accounts();
        list->addAccount(account);
        if (list->count() == 1) {
            list->setDefaultAccount(account);
        }
        hide();
        emit signedIn();
    });

    window->installEventFilter(this);
    hide();
}

void QVSignIn::present(const QImage& shot)
{
    m_cover->setArtwork(shot, QIcon());
    setGeometry(parentWidget()->rect());
    show();
    raise();
    setFocus();
}

bool QVSignIn::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == parentWidget() && event->type() == QEvent::Resize) {
        setGeometry(parentWidget()->rect());
    }
    return QWidget::eventFilter(watched, event);
}

void QVSignIn::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    // the close button sits in the window's top right corner, where the title bar's own would be
    m_close->adjustSize();
    m_close->move(width() - m_close->width() - 1, 1);
    m_close->raise();
}
