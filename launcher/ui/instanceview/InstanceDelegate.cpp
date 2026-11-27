// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Prism Launcher - Minecraft Launcher
 *  Copyright (C) 2022 Sefa Eyeoglu <contact@scrumplex.net>
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * This file incorporates work covered by the following copyright and
 * permission notice:
 *
 *      Copyright 2013-2021 MultiMC Contributors
 *
 *      Licensed under the Apache License, Version 2.0 (the "License");
 *      you may not use this file except in compliance with the License.
 *      You may obtain a copy of the License at
 *
 *          http://www.apache.org/licenses/LICENSE-2.0
 *
 *      Unless required by applicable law or agreed to in writing, software
 *      distributed under the License is distributed on an "AS IS" BASIS,
 *      WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *      See the License for the specific language governing permissions and
 *      limitations under the License.
 */

#include "InstanceDelegate.h"
#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QHash>
#include <QImageReader>
#include <QPainter>
#include <QPainterPath>

#include <QIcon>
#include <QTextEdit>
#include "BaseInstance.h"
#include "FileSystem.h"
#include "InstanceList.h"
#include "InstanceView.h"
#include "Application.h"
#include "MMCTime.h"
#include "launch/LaunchTask.h"
#include "ui/QVMotion.h"

namespace {
// card metrics, shared by painting, size hint, hit testing and the inline rename editor
constexpr int CardWidth = 264;  // equal to InstanceView::m_itemWidth
constexpr int CardHeight = 138;
constexpr int Pad = 20;
constexpr int IconSide = 22;
constexpr int NameLeft = Pad + IconSide + 10;
constexpr int NameHeight = 26;
constexpr int ChipTop = Pad + NameHeight + 8;
constexpr int ChipHeight = 16;
constexpr int ChipGap = 5;
constexpr int FooterHeight = 14;
constexpr int FooterTop = CardHeight - Pad - FooterHeight;
constexpr qreal Radius = 10.0;
constexpr int DecodeSize = 296;  // screenshots are kept at this size (enough for the cover, which blurs them)

QColor withAlpha(QColor color, qreal alpha)
{
    color.setAlphaF(qBound(0.0, alpha, 1.0));
    return color;
}

/// newest screenshot of an instance, decoded once and kept small; the folder is re-checked at most once a second
QImage artworkFor(BaseInstance* instance)
{
    struct Entry {
        qint64 stamp = -1;
        QImage image;
        QElapsedTimer checked;
    };
    static QHash<QString, Entry> cache;

    auto& entry = cache[instance->id()];
    if (entry.checked.isValid() && entry.checked.elapsed() < 1000) {
        return entry.image;
    }
    entry.checked.start();

    const QDir dir(FS::PathCombine(instance->gameRoot(), "screenshots"));
    const QFileInfo dirInfo(dir.absolutePath());
    const qint64 stamp = dirInfo.exists() ? dirInfo.lastModified().toMSecsSinceEpoch() : 0;
    if (stamp == entry.stamp) {
        return entry.image;
    }
    entry.stamp = stamp;
    entry.image = {};
    const auto shots = dir.entryInfoList({ "*.png", "*.jpg", "*.jpeg" }, QDir::Files, QDir::Time);
    for (const auto& shot : shots) {
        QImage image = QImageReader(shot.absoluteFilePath()).read();
        if (!image.isNull()) {
            entry.image = image.scaled(DecodeSize * 2, DecodeSize, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                              .convertToFormat(QImage::Format_ARGB32_Premultiplied);
            break;
        }
    }
    return entry.image;
}

/// a small outlined pill sized to its text, at the top left of `at`; returns its width
int paintChip(QPainter* painter, const QRect& at, const QString& text, const QColor& fill, const QColor& line, const QColor& ink, const QFont& font)
{
    const QRectF chip(at.left() + 0.5, at.top() + 0.5, QFontMetrics(font).horizontalAdvance(text) + 18, at.height() - 1);
    painter->setPen(line.alpha() ? QPen(line, 1) : Qt::NoPen);
    painter->setBrush(fill);
    painter->drawRoundedRect(chip, chip.height() / 2.0, chip.height() / 2.0);
    painter->setFont(font);
    painter->setPen(ink);
    painter->drawText(chip, Qt::AlignCenter, text);
    return int(chip.width()) + 1;
}
}  // namespace

ListViewDelegate::ListViewDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

QRect ListViewDelegate::arrowRect(const QRect& card)
{
    return { card.left() + CardWidth - Pad - 64, card.top() + FooterTop - 10, 64 + Pad, FooterHeight + 20 };
}

QImage ListViewDelegate::artwork(BaseInstance* instance)
{
    return instance ? artworkFor(instance) : QImage();
}

void ListViewDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    QStyleOptionViewItem opt = option;
    initStyleOption(&opt, index);
    // application palette: the library view is transparent (ambient background), which makes the view's own
    // background roles transparent too
    const QPalette pal = QApplication::palette();
    const QColor ink = pal.color(QPalette::Text);

    // animation progress comes from the view; elsewhere (drag pixmaps) fall back to the static state
    const auto* view = qobject_cast<const InstanceView*>(opt.widget);
    const auto ease = QVMotion::curve();
    const qreal hover = ease.valueForProgress(view ? view->hoverProgress(index) : (opt.state & QStyle::State_MouseOver ? 1 : 0));
    const qreal select = ease.valueForProgress(view ? view->selectProgress(index) : (opt.state & QStyle::State_Selected ? 1 : 0));

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);

    const qreal appear = view ? view->appearProgress(index) : 1.0;
    if (appear < 1) {
        painter->setOpacity(ease.valueForProgress(appear));
        painter->translate(0, 6 * (1 - ease.valueForProgress(appear)));
    }

    auto instance = (BaseInstance*)index.data(InstanceList::InstancePointerRole).value<void*>();
    const bool running = instance && instance->isRunning();
    const QRect card(opt.rect.left(), opt.rect.top(), CardWidth, CardHeight);

    // flat raised tile, a touch lighter under the pointer; a quiet ring marks the selection
    painter->setPen(select > 0.01 ? QPen(withAlpha(ink, 0.5 * select), 1) : Qt::NoPen);
    painter->setBrush(withAlpha(ink, 0.045 + 0.025 * hover));
    painter->drawRoundedRect(QRectF(card).adjusted(0.5, 0.5, -0.5, -0.5), Radius, Radius);

    // icon and title
    const QRect iconRect(card.left() + Pad, card.top() + Pad + 2, IconSide, IconSide);
    painter->setRenderHint(QPainter::SmoothPixmapTransform, false);  // pixel icons stay crisp
    opt.icon.paint(painter, iconRect, Qt::AlignCenter, QIcon::Normal, QIcon::Off);
    painter->setRenderHint(QPainter::SmoothPixmapTransform, true);

    // status chip (top right) takes room from the title
    int statusWidth = 0;
    if (instance && (running || instance->hasCrashed() || instance->hasVersionBroken())) {
        QFont statusFont("JetBrains Mono");
        statusFont.setPointSizeF(6.5);
        statusFont.setWeight(QFont::Medium);
        QString text;
        if (running) {
            // the launch covers downloads and checks before the game exists; say which phase this is
            text = instance->getLaunchTask() && instance->getLaunchTask()->pid() > 0 ? tr("RUNNING") : tr("LAUNCHING");
        } else {
            text = instance->hasCrashed() ? tr("CRASHED") : tr("BROKEN");
        }
        const int w = QFontMetrics(statusFont).horizontalAdvance(text) + 18;
        const QRect at(card.right() + 1 - Pad - w, card.top() + Pad + 5, w, ChipHeight + 2);
        if (running) {
            paintChip(painter, at, text, ink, Qt::transparent, pal.color(QPalette::Window), statusFont);
        } else {
            paintChip(painter, at, text, withAlpha(Qt::black, 0.55), withAlpha(ink, 0.2), ink, statusFont);
        }
        statusWidth = w + 8;
    }

    QFont nameFont("Archivo Expanded");
    nameFont.setWeight(QFont::ExtraBold);
    nameFont.setPointSizeF(11);
    const QFontMetrics nameMetrics(nameFont);
    const QRect nameRect(card.left() + NameLeft, card.top() + Pad, CardWidth - NameLeft - Pad - statusWidth, NameHeight);
    painter->setFont(nameFont);
    painter->setPen(ink);
    painter->drawText(nameRect, Qt::AlignLeft | Qt::AlignVCenter,
                      nameMetrics.elidedText(index.data().toString().toUpper(), Qt::ElideRight, nameRect.width()));

    if (instance) {
        // tags: version and loaders as faint outlined pills, wrapping onto a second row; the rest becomes "..."
        QFont chipFont("Archivo");
        chipFont.setPointSizeF(6.8);
        const QFontMetrics chipMetrics(chipFont);
        const QColor chipLine = withAlpha(ink, 0.09), chipInk = withAlpha(ink, 0.3 + 0.1 * hover);
        int x = card.left() + Pad, row = 0;
        const int limit = card.right() + 1 - Pad;
        for (const QString& tag : instance->getCardDescription().split(QStringLiteral(" · "), Qt::SkipEmptyParts)) {
            const int w = chipMetrics.horizontalAdvance(tag) + 18;
            if (x + w > limit) {
                if (row == 1) {
                    painter->setFont(chipFont);
                    painter->setPen(chipInk);
                    painter->drawText(QRect(x, card.top() + ChipTop + (ChipHeight + ChipGap), 20, ChipHeight), Qt::AlignLeft | Qt::AlignVCenter,
                                      QStringLiteral("..."));
                    break;
                }
                row = 1;
                x = card.left() + Pad;
            }
            x += paintChip(painter, QRect(x, card.top() + ChipTop + row * (ChipHeight + ChipGap), w, ChipHeight), tag, Qt::transparent, chipLine,
                           chipInk, chipFont) +
                 ChipGap;
        }

        // footer: play time beside a small clock
        const qreal footerMid = card.top() + FooterTop + FooterHeight / 2.0;
        const QPointF clock(card.left() + Pad + 5, footerMid);
        painter->setPen(QPen(withAlpha(ink, 0.5), 1.3));
        painter->setBrush(Qt::NoBrush);
        painter->drawEllipse(clock, 5, 5);
        painter->drawLine(clock, clock + QPointF(0, -2.8));
        painter->drawLine(clock, clock + QPointF(2.2, 0));
        QFont footFont("Archivo");
        footFont.setPointSizeF(8);
        footFont.setWeight(QFont::Bold);
        painter->setFont(footFont);
        painter->setPen(ink);
        const QString played =
            instance->totalTimePlayed() > 0
                ? Time::prettifyDuration(instance->totalTimePlayed(), APPLICATION->settings()->get("ShowGameTimeWithoutDays").toBool())
                : tr("New");
        painter->drawText(QRect(card.left() + Pad + 17, card.top() + FooterTop - 2, CardWidth / 2, FooterHeight + 4),
                          Qt::AlignLeft | Qt::AlignVCenter, played);

        // the arrow: a long grey stroke with a small head; it brightens and reaches out on hover
        const qreal right = card.right() + 1 - Pad;
        const qreal length = 52 + 8 * hover;
        const QColor arrow = withAlpha(ink, 0.3 + 0.7 * hover);
        painter->setPen(QPen(arrow, 2, Qt::SolidLine, Qt::RoundCap));
        painter->drawLine(QPointF(right - length, footerMid), QPointF(right - 6, footerMid));
        painter->setPen(Qt::NoPen);
        painter->setBrush(arrow);
        painter->drawPolygon(QPolygonF{ QPointF(right - 8, footerMid - 4.5), QPointF(right, footerMid), QPointF(right - 8, footerMid + 4.5) });
    }

    painter->restore();
}

QSize ListViewDelegate::sizeHint([[maybe_unused]] const QStyleOptionViewItem& option, [[maybe_unused]] const QModelIndex& index) const
{
    return { CardWidth, CardHeight };
}

class NoReturnTextEdit : public QTextEdit {
    Q_OBJECT
   public:
    explicit NoReturnTextEdit(QWidget* parent) : QTextEdit(parent)
    {
        setTextInteractionFlags(Qt::TextEditorInteraction);
        setHorizontalScrollBarPolicy(Qt::ScrollBarPolicy::ScrollBarAlwaysOff);
        setVerticalScrollBarPolicy(Qt::ScrollBarPolicy::ScrollBarAlwaysOff);
    }
    bool event(QEvent* event) override
    {
        auto eventType = event->type();
        if (eventType == QEvent::KeyPress || eventType == QEvent::KeyRelease) {
            QKeyEvent* keyEvent = static_cast<QKeyEvent*>(event);
            auto key = keyEvent->key();
            if ((key == Qt::Key_Return || key == Qt::Key_Enter) && eventType == QEvent::KeyPress) {
                emit editingDone();
                return true;
            }
            if (key == Qt::Key_Tab) {
                return true;
            }
        }
        return QTextEdit::event(event);
    }
   signals:
    void editingDone();
};

void ListViewDelegate::updateEditorGeometry(QWidget* editor,
                                            const QStyleOptionViewItem& option,
                                            [[maybe_unused]] const QModelIndex& index) const
{
    // rename in place over the name line of the card
    editor->setGeometry(option.rect.left() + NameLeft - 6, option.rect.top() + Pad - 4, CardWidth - NameLeft - Pad + 10, NameHeight + 8);
}

void ListViewDelegate::setEditorData(QWidget* editor, const QModelIndex& index) const
{
    auto text = index.data(Qt::EditRole).toString();
    QTextEdit* realEditor = qobject_cast<NoReturnTextEdit*>(editor);
    realEditor->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    realEditor->append(text);
    realEditor->selectAll();
    realEditor->document()->clearUndoRedoStacks();
}

void ListViewDelegate::setModelData(QWidget* editor, QAbstractItemModel* model, const QModelIndex& index) const
{
    QTextEdit* realEditor = qobject_cast<NoReturnTextEdit*>(editor);
    QString text = realEditor->toPlainText();
    const auto before = model->data(index).toString();
    if (model->setData(index, text)) {
        emit textChanged(before, model->data(index).toString());
    }
}

QWidget* ListViewDelegate::createEditor(QWidget* parent,
                                        [[maybe_unused]] const QStyleOptionViewItem& option,
                                        [[maybe_unused]] const QModelIndex& index) const
{
    auto editor = new NoReturnTextEdit(parent);
    connect(editor, &NoReturnTextEdit::editingDone, this, &ListViewDelegate::editingDone);
    return editor;
}

void ListViewDelegate::editingDone()
{
    NoReturnTextEdit* editor = qobject_cast<NoReturnTextEdit*>(sender());
    emit commitData(editor);
    emit closeEditor(editor);
}

#include "InstanceDelegate.moc"
