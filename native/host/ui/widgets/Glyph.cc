// SPDX-License-Identifier: GPL-3.0-or-later
#include "Glyph.hh"
#include "Theme.hh"
#include <QColor>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QPixmap>
#include <QPointF>
#include <QPolygonF>
#include <QRectF>
namespace bts {
QIcon icon(Glyph glyph)
{
  QIcon result;
  for (QIcon::Mode mode : {QIcon::Normal, QIcon::Disabled}) {
    QPixmap pixmap(32, 32);
    pixmap.setDevicePixelRatio(2);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(QColor(mode == QIcon::Disabled ? bts::theme::Muted : bts::theme::Text),
                  1.2,
                  Qt::SolidLine,
                  Qt::RoundCap,
                  Qt::RoundJoin));
    if (glyph == Glyph::Warning && mode == QIcon::Normal)
      p.setPen(QPen(QColor(bts::theme::Warning), 1.2, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    switch (glyph) {
      case Glyph::Back:
        p.drawLine(QPointF(3, 8), QPointF(13, 8));
        p.drawPolyline(QPolygonF({{7, 4}, {3, 8}, {7, 12}}));
        break;
      case Glyph::Forward:
        p.drawLine(QPointF(3, 8), QPointF(13, 8));
        p.drawPolyline(QPolygonF({{9, 4}, {13, 8}, {9, 12}}));
        break;
      case Glyph::Up:
        p.drawLine(QPointF(8, 3), QPointF(8, 13));
        p.drawPolyline(QPolygonF({{4, 7}, {8, 3}, {12, 7}}));
        break;
      case Glyph::NewFolder:
        p.drawPolyline(QPolygonF({{9, 13}, {2, 13}, {2, 4}, {7, 4}, {9, 6}, {14, 6}, {14, 9}}));
        p.drawLine(QPointF(12.5, 10), QPointF(12.5, 15));
        p.drawLine(QPointF(10, 12.5), QPointF(15, 12.5));
        break;
      case Glyph::Warning:
        p.drawPolygon(QPolygonF({{8, 2}, {14.5, 13.5}, {1.5, 13.5}}));
        p.drawLine(QPointF(8, 6.5), QPointF(8, 9.5));
        p.drawPoint(QPointF(8, 11.6));
        break;
      case Glyph::Symmetry: {
        const QColor tint = p.pen().color();
        p.drawLine(QPointF(8, 1.5), QPointF(8, 14.5));
        p.setBrush(tint);
        p.drawPolygon(QPolygonF({{6, 4}, {6, 12}, {2, 8}}));
        p.setBrush(Qt::NoBrush);
        p.drawPolygon(QPolygonF({{10, 4}, {10, 12}, {14, 8}}));
        break;
      }
      case Glyph::SymmetryManipulator:
        p.drawLine(QPointF(8, 1.5), QPointF(8, 14.5));
        p.drawLine(QPointF(2, 8), QPointF(14, 8));
        p.drawLine(QPointF(2, 8), QPointF(5, 5));
        p.drawLine(QPointF(2, 8), QPointF(5, 11));
        p.drawLine(QPointF(14, 8), QPointF(11, 5));
        p.drawLine(QPointF(14, 8), QPointF(11, 11));
        break;
      case Glyph::HideExcluded: {
        const QColor tint = p.pen().color();
        p.drawRect(QRectF(2, 2, 12, 12));
        p.fillRect(QRectF(2.7, 2.7, 5.3, 10.6), tint);
        break;
      }
      case Glyph::LazyMouse: {
        const QColor tint = p.pen().color();
        p.drawEllipse(QRectF(2.5, 2.5, 11, 11));
        p.drawLine(QPointF(5.2, 10.8), QPointF(9, 7));
        p.setBrush(tint);
        p.drawEllipse(QPointF(10.4, 5.6), 2, 2);
        p.setBrush(Qt::NoBrush);
        break;
      }
      case Glyph::Swap:
        p.drawLine(QPointF(2.5, 5), QPointF(13.5, 5));
        p.drawPolyline(QPolygonF({{10.5, 2}, {13.5, 5}, {10.5, 8}}));
        p.drawLine(QPointF(13.5, 11), QPointF(2.5, 11));
        p.drawPolyline(QPolygonF({{5.5, 8}, {2.5, 11}, {5.5, 14}}));
        break;
      case Glyph::More:
        p.drawLine(QPointF(4.5, 6.5), QPointF(8, 10));
        p.drawLine(QPointF(8, 10), QPointF(11.5, 6.5));
        break;
      case Glyph::Material:
        p.drawEllipse(QRectF(2, 2, 12, 12));
        p.drawArc(QRectF(2, 5, 12, 6), 0, 180 * 16);
        p.drawArc(QRectF(5, 2, 6, 12), 90 * 16, 180 * 16);
        break;
      case Glyph::Path: {
        QPainterPath curve;
        curve.moveTo(3, 13);
        curve.cubicTo(5, 1, 10, 15, 13, 3);
        p.drawPath(curve);
        p.drawEllipse(QPointF(3, 13), 1.5, 1.5);
        p.drawEllipse(QPointF(13, 3), 1.5, 1.5);
        break;
      }
      case Glyph::Smudge: {
        QPainterPath hand;
        hand.moveTo(3, 14);
        hand.lineTo(2, 9);
        hand.cubicTo(2, 7, 4, 7, 5, 9);
        hand.lineTo(5, 4);
        hand.cubicTo(5, 2, 7, 2, 7, 4);
        hand.lineTo(7, 8);
        hand.lineTo(8, 5);
        hand.cubicTo(9, 4, 10, 5, 10, 7);
        hand.lineTo(10, 8);
        hand.cubicTo(13, 7, 14, 9, 13, 12);
        hand.lineTo(11, 15);
        p.drawPath(hand);
        break;
      }
      case Glyph::Brush:
      case Glyph::Picker:
        p.drawLine(QPointF(6, 10), QPointF(12, 3));
        p.drawLine(QPointF(8, 12), QPointF(14, 5));
        p.drawLine(QPointF(12, 3), QPointF(14, 5));
        p.drawEllipse(QRectF(2, 10, 5, 4));
        break;
      case Glyph::Eraser:
        p.drawPolygon(QPolygonF({{2, 10}, {8, 3}, {14, 8}, {9, 14}, {6, 14}}));
        p.drawLine(QPointF(5, 7), QPointF(11, 12));
        break;
      case Glyph::Projection:
        p.drawRect(QRectF(2, 2, 12, 12));
        p.drawLine(QPointF(2, 14), QPointF(8, 7));
        p.drawLine(QPointF(8, 7), QPointF(14, 14));
        p.drawEllipse(QPointF(11, 5), 1, 1);
        break;
      case Glyph::Fill:
        p.drawPolygon(QPolygonF({{2, 8}, {8, 2}, {13, 7}, {7, 13}}));
        p.drawLine(QPointF(3, 8), QPointF(12, 8));
        p.drawLine(QPointF(13, 11), QPointF(14, 14));
        break;
      case Glyph::Clone:
        p.drawEllipse(QRectF(6, 2, 4, 5));
        p.drawRect(QRectF(4, 10, 8, 3));
        p.drawLine(QPointF(8, 7), QPointF(8, 10));
        p.drawLine(QPointF(2, 15), QPointF(14, 15));
        break;
      case Glyph::Folder:
        p.drawPolygon(QPolygonF({{2, 4}, {7, 4}, {9, 6}, {14, 6}, {14, 13}, {2, 13}}));
        break;
      case Glyph::Mask:
        p.drawEllipse(QRectF(2, 2, 12, 12));
        p.drawLine(QPointF(8, 2), QPointF(8, 14));
        p.drawLine(QPointF(4, 5), QPointF(8, 5));
        p.drawLine(QPointF(3, 8), QPointF(8, 8));
        p.drawLine(QPointF(4, 11), QPointF(8, 11));
        break;
      case Glyph::Trash:
        p.drawRect(QRectF(4, 5, 8, 9));
        p.drawLine(QPointF(2, 3), QPointF(14, 3));
        p.drawLine(QPointF(6, 1), QPointF(10, 1));
        p.drawLine(QPointF(7, 7), QPointF(7, 12));
        p.drawLine(QPointF(10, 7), QPointF(10, 12));
        break;
      case Glyph::Settings:
        for (int x : {4, 8, 12}) {
          p.drawLine(QPointF(x, 2), QPointF(x, 14));
        }
        p.drawEllipse(QPointF(4, 5), 1.5, 1.5);
        p.drawEllipse(QPointF(8, 11), 1.5, 1.5);
        p.drawEllipse(QPointF(12, 7), 1.5, 1.5);
        break;
      case Glyph::History:
      case Glyph::Reset:
        p.drawArc(QRectF(2, 2, 12, 12), 45 * 16, 285 * 16);
        p.drawPolyline(QPolygonF({{2, 2}, {2, 6}, {6, 6}}));
        if (glyph == Glyph::History) {
          p.drawPolyline(QPolygonF({{8, 4}, {8, 8}, {11, 10}}));
        }
        break;
      case Glyph::Console:
        p.drawRect(QRectF(1, 2, 14, 12));
        p.drawPolyline(QPolygonF({{4, 6}, {7, 8}, {4, 10}}));
        p.drawLine(QPointF(9, 11), QPointF(12, 11));
        break;
      case Glyph::Shelf:
        p.drawRect(QRectF(1, 2, 14, 12));
        p.drawLine(QPointF(1, 8), QPointF(15, 8));
        for (int x : {4, 8, 12}) {
          p.drawPoint(QPointF(x, 11));
        }
        break;
      case Glyph::Close:
        p.drawLine(QPointF(4, 4), QPointF(12, 12));
        p.drawLine(QPointF(12, 4), QPointF(4, 12));
        break;
      case Glyph::Plus:
        p.drawLine(QPointF(8, 3), QPointF(8, 13));
        p.drawLine(QPointF(3, 8), QPointF(13, 8));
        break;
      case Glyph::Redo:
        p.translate(16, 0);
        p.scale(-1, 1);
        [[fallthrough]];
      case Glyph::Undo: {
        QPainterPath path;
        path.moveTo(3, 6);
        path.cubicTo(13, 3, 15, 7, 13, 12);
        p.drawPath(path);
        p.drawPolyline(QPolygonF({{6, 2}, {2, 6}, {6, 10}}));
        break;
      }
      case Glyph::Filter:
        p.drawPolyline(QPolygonF({{2, 3}, {14, 3}, {9, 8}, {9, 13}, {7, 14}, {7, 8}, {2, 3}}));
        break;
      case Glyph::View:
        p.drawPolygon(QPolygonF({{8, 1}, {14, 5}, {14, 11}, {8, 15}, {2, 11}, {2, 5}}));
        p.drawPolyline(QPolygonF({{2, 5}, {8, 9}, {14, 5}}));
        p.drawLine(QPointF(8, 9), QPointF(8, 15));
        break;
    }
    p.end();
    result.addPixmap(pixmap, mode);
  }
  return result;
}
}  // namespace bts
