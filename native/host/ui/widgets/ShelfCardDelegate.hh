// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "InlineNameDelegate.hh"
#include "Theme.hh"
#include <QApplication>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QTextLayout>
namespace bts {
// Keep rename delivery and drag roles in InlineNameDelegate. Painting only
// consumes the existing GPU/embedded icon; it never evaluates a material.
class ShelfCardDelegate final : public InlineNameDelegate {
 public:
  using InlineNameDelegate::InlineNameDelegate;
  void paint(QPainter *painter,
             const QStyleOptionViewItem &option,
             const QModelIndex &index) const override
  {
    QStyleOptionViewItem style(option);
    initStyleOption(&style, index);
    const auto text = style.text;
    const auto icon = style.icon;
    style.text.clear();
    style.icon = {};
    style.features &= ~QStyleOptionViewItem::HasDecoration;
    const auto *widget = style.widget;
    (widget ? widget->style() : QApplication::style())
        ->drawControl(QStyle::CE_ItemViewItem, &style, painter, widget);
    painter->save();
    // The cell holds the thumbnail and two title lines, so a two-line title ends one line
    // above the next thumbnail, as far from it as a one-line title (C-P3-33). The shelf
    // sets the cell height to 104 + one line.
    const int icon_size = qMin(style.rect.width() - 6,
                               qMax(16, style.rect.height() - 32 - style.fontMetrics.height()));
    const QRect image(
        style.rect.center().x() - icon_size / 2, style.rect.top() + 2, icon_size, icon_size);
    // Thumbnails share the control radius, like every other frame (6 px).
    {
      QPainterPath rounded;
      rounded.addRoundedRect(QRectF(image), theme::RadiusPx, theme::RadiusPx);
      painter->save();
      painter->setRenderHint(QPainter::Antialiasing);
      painter->setClipPath(rounded);
      icon.paint(painter,
                 image,
                 Qt::AlignCenter,
                 style.state & QStyle::State_Enabled ? QIcon::Normal : QIcon::Disabled);
      painter->restore();
    }
    painter->setFont(style.font);
    painter->setPen(style.palette.color(
        style.state & QStyle::State_Selected ? QPalette::HighlightedText : QPalette::Text));
    const qreal width = qMax(0, style.rect.width() - 4);
    QTextLayout layout(text, style.font);
    QTextOption text_option;
    text_option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    layout.setTextOption(text_option);
    layout.beginLayout();
    auto first = layout.createLine();
    if (first.isValid())
      first.setLineWidth(width);
    const int split = first.isValid() ? first.textLength() : 0;
    layout.endLayout();
    const int line_height = style.fontMetrics.height();
    const QRect first_rect(style.rect.left() + 2, image.bottom() + 2, int(width), line_height);
    painter->drawText(first_rect, Qt::AlignHCenter | Qt::AlignTop, text.left(split).trimmed());
    if (split < text.size())
      painter->drawText(
          first_rect.translated(0, line_height),
          Qt::AlignHCenter | Qt::AlignTop,
          style.fontMetrics.elidedText(text.mid(split).trimmed(), Qt::ElideRight, int(width)));
    painter->restore();
  }
};
}  // namespace bts
