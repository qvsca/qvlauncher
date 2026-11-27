/* Copyright 2013-2021 MultiMC Contributors
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#pragma once

#include <QEvent>
#include <QListView>
#include <QPainter>
#include <QScrollBar>
#include <QStyledItemDelegate>

class BasePage;
const int pageIconSize = 24;

/// Section index: icon + label rows; icons are recoloured to the text ink so every page reads in one monochrome
/// family (third-party marks keep their shape). The selected row is lifted onto a raised surface.
class PageViewDelegate : public QStyledItemDelegate {
   public:
    PageViewDelegate(QObject* parent) : QStyledItemDelegate(parent) {}

    static constexpr int IconSize = 16;

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const int text = option.fontMetrics.horizontalAdvance(index.data(Qt::DisplayRole).toString());
        return { 14 + IconSize + 11 + text + 18, 32 };
    }

    static QPixmap tinted(const QIcon& icon, const QColor& ink, qreal dpr)
    {
        QPixmap pixmap = icon.pixmap(QSize(IconSize, IconSize), dpr);
        if (pixmap.isNull()) {
            return pixmap;
        }
        QPainter painter(&pixmap);
        painter.setCompositionMode(QPainter::CompositionMode_SourceIn);
        painter.fillRect(QRect(QPoint(0, 0), pixmap.deviceIndependentSize().toSize()), ink);
        return pixmap;
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        const bool selected = option.state & QStyle::State_Selected;
        const bool hovered = option.state & QStyle::State_MouseOver;
        const QColor ink = option.palette.color(QPalette::Text);
        auto tone = [&ink](qreal alpha) {
            QColor c = ink;
            c.setAlphaF(alpha);
            return c;
        };
        // centred lists (the settings card) highlight a pill around the entry; others a full-width row
        const bool centred = option.widget && option.widget->property("qvCentered").toBool();

        painter->save();
        painter->setRenderHint(QPainter::Antialiasing);
        QFont font = option.font;
        font.setWeight(selected ? QFont::DemiBold : QFont::Normal);
        const QString text = index.data(Qt::DisplayRole).toString();
        QRectF row = QRectF(option.rect).adjusted(4, 2, -6, -2);
        int x = int(row.left()) + 10;
        if (centred) {
            const int content = IconSize + 9 + QFontMetrics(font).horizontalAdvance(text);
            x = option.rect.center().x() - content / 2;
            row = QRectF(x - 16, option.rect.top() + 2, content + 32, option.rect.height() - 4).intersected(QRectF(option.rect));
        }
        if (selected || hovered) {
            painter->setPen(selected && !centred ? QPen(tone(0.11), 1) : Qt::NoPen);
            painter->setBrush(centred ? tone(selected ? 0.09 : 0.04) : selected ? option.palette.color(QPalette::Light) : tone(0.03));
            painter->drawRoundedRect(row, 8, 8);
        }

        const qreal emphasis = selected ? 1.0 : hovered ? 0.85 : 0.55;
        const QPixmap icon = tinted(index.data(Qt::DecorationRole).value<QIcon>(), tone(emphasis),
                                    painter->device() ? painter->device()->devicePixelRatioF() : 1.0);
        if (!icon.isNull()) {
            painter->drawPixmap(QPoint(x, option.rect.center().y() - IconSize / 2 + 1), icon);
        }
        x += IconSize + (centred ? 9 : 11);

        painter->setFont(font);
        painter->setPen(tone(selected ? 1.0 : hovered ? 0.85 : 0.6));
        const QRect textRect(x, option.rect.top(), int(row.right()) - x - (centred ? 0 : 6), option.rect.height());
        painter->drawText(textRect, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(font).elidedText(text, Qt::ElideRight, textRect.width()));
        painter->restore();
    }
};

class PageModel : public QAbstractListModel {
   public:
    PageModel(QObject* parent = 0) : QAbstractListModel(parent)
    {
        QPixmap empty(pageIconSize, pageIconSize);
        empty.fill(Qt::transparent);
        m_emptyIcon = QIcon(empty);
    }
    virtual ~PageModel() {}

    int rowCount(const QModelIndex& parent = QModelIndex()) const { return parent.isValid() ? 0 : m_pages.size(); }
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const
    {
        switch (role) {
            case Qt::DisplayRole:
                return m_pages.at(index.row())->displayName();
            case Qt::DecorationRole: {
                QIcon icon = m_pages.at(index.row())->icon();
                if (icon.isNull())
                    icon = m_emptyIcon;
                // HACK: fixes icon stretching on windows. TODO: report Qt bug for this
                return QIcon(icon.pixmap(QSize(48, 48)));
            }
        }
        return QVariant();
    }

    void setPages(const QList<BasePage*>& pages)
    {
        beginResetModel();
        m_pages = pages;
        endResetModel();
    }
    const QList<BasePage*>& pages() const { return m_pages; }

    BasePage* findPageEntryById(QString id)
    {
        for (auto page : m_pages) {
            if (page->id() == id)
                return page;
        }
        return nullptr;
    }

    QList<BasePage*> m_pages;
    QIcon m_emptyIcon;
};

class PageView : public QListView {
   public:
    PageView(QWidget* parent = 0) : QListView(parent)
    {
        setSizePolicy(QSizePolicy::MinimumExpanding, QSizePolicy::Expanding);
        setItemDelegate(new PageViewDelegate(this));
        setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        setMouseTracking(true);
        setAttribute(Qt::WA_Hover);
        setFrameShape(QFrame::NoFrame);
    }

    virtual QSize sizeHint() const
    {
        int width = qMax(176, sizeHintForColumn(0) + frameWidth() * 2 + 14);
        if (verticalScrollBar()->isVisible())
            width += verticalScrollBar()->width();
        return QSize(width, 100);
    }

    virtual bool eventFilter(QObject* obj, QEvent* event)
    {
        if (obj == verticalScrollBar() && (event->type() == QEvent::Show || event->type() == QEvent::Hide))
            updateGeometry();
        return QListView::eventFilter(obj, event);
    }
};
