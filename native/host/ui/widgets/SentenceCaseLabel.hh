// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// A label that shows its text in sentence case while text() keeps the value
// the code set. Panel titles such as "PROPERTIES - FILL" are compared by text
// in several places; this changes only what is drawn (clean-design: sentence
// case everywhere, no all-caps headings).
#include <QLabel>
#include <QPainter>
#include <QRegularExpression>
#include <QStringList>
namespace bts {
// Each " - " or " — " separated part that is written all in capitals becomes
// sentence case. A part with lower-case letters (a layer name) is left alone.
inline QString sentence_case(const QString &text)
{
  static const QRegularExpression separator(QStringLiteral("( - | — )"));
  QString result;
  qsizetype start = 0;
  auto convert = [](QString part) {
    if (part != part.toUpper() || part.toLower() == part)
      return part;
    part = part.toLower();
    for (qsizetype i = 0; i < part.size(); ++i)
      if (part[i].isLetter()) {
        part[i] = part[i].toUpper();
        break;
      }
    return part;
  };
  auto match = separator.globalMatch(text);
  while (match.hasNext()) {
    const auto m = match.next();
    result += convert(text.mid(start, m.capturedStart() - start)) + m.captured();
    start = m.capturedEnd();
  }
  return result + convert(text.mid(start));
}
class SentenceCaseLabel final : public QLabel {
 public:
  using QLabel::QLabel;

 protected:
  void paintEvent(QPaintEvent *) override
  {
    QPainter painter(this);
    painter.setPen(palette().color(isEnabled() ? QPalette::Active : QPalette::Disabled,
                                   foregroundRole()));
    const QRect area = contentsRect().adjusted(margin(), margin(), -margin(), -margin());
    painter.drawText(area,
                     int(alignment()) | Qt::TextSingleLine,
                     fontMetrics().elidedText(sentence_case(text()), Qt::ElideRight, area.width()));
  }
};
}  // namespace bts
