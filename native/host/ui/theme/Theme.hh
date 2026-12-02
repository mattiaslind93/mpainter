// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QColor>
#include <QFont>
#include <QFontMetrics>
#include <QFontMetricsF>
#include <QPalette>
#include <QString>
#include <QWidget>
#include <cmath>
class QApplication;
namespace bts::theme {
// Set by apply() where the platform reports "Reduce motion" (macOS). Read it
// when a transition starts; when true, switch at once instead of animating.
inline bool (*reduce_motion_source)() = nullptr;
// MPAINTER_REDUCE_MOTION overrides the system setting: 1 turns motion off, 0
// turns it on, unset (or anything else) follows the system. It exists so a
// test or a user without the system switch can see the reduced behaviour.
inline int reduce_motion_override()
{
  static const int value = [] {
    const QByteArray text = qgetenv("MPAINTER_REDUCE_MOTION").trimmed();
    return text == "1" ? 1 : text == "0" ? 0 : -1;
  }();
  return value;
}
inline bool reduce_motion()
{
  if (const int forced = reduce_motion_override(); forced >= 0)
    return forced == 1;
  return reduce_motion_source && reduce_motion_source();
}
// Neutrals follow clean-design's dark theme (standards/design/clean-design,
// assets/tokens.json): faintly cool greys that sit close together, so the
// difference between canvas, panel and paper is felt rather than seen.
// Turquoise from Blender's Turquoise Dark (assets/theme/Turquoise_Dark.xml)
// stays the one accent. Black/White are endpoints for value ramps, never panel
// backgrounds. Contrast ratios below are WCAG 2.1, checked when the values were
// set (2026-12-01).
//
// Surface ladder, darkest first:
//   Recessed #1B1D1F < Canvas #1F2124 < Surface #26282C < Paper #2A2D31
//   < Input/fill #303338 < Raised #34373C < Hover #3D4147
inline constexpr auto Recessed = "#1B1D1F";
// Lists, the shelf, the space behind panels (clean-design canvas).
inline constexpr auto Canvas = "#1F2124";
// Panels, docks, dialogs and the main window (clean-design sidebar).
inline constexpr auto Surface = "#26282C";
// Something lifted off the panel: menus, popovers, tooltips, group boxes,
// toolbars (clean-design paper).
inline constexpr auto Paper = "#2A2D31";
// Buttons and tool buttons at rest: one step above the input fill so a field
// and a button next to each other still read as different things.
inline constexpr auto Raised = "#34373C";
inline constexpr auto Hover = "#3D4147";
// Checkbox and radio interiors (fill) and outlines (lineStrong).
inline constexpr auto OptionInner = "#303338";
inline constexpr auto OptionOutline = "#4A4E54";
inline constexpr auto OptionItem = "#FFFFFF";
// Hairlines: control outlines, separators between sections (clean-design line).
inline constexpr auto Border = "#3A3D42";
inline constexpr auto LineStrong = "#4A4E54";
// The seam between major regions (viewport, dock areas).
inline constexpr auto Separator = "#1B1D1F";
// Text #F3F4F6: 13.4:1 on Surface, 11.5:1 on Input.
inline constexpr auto Text = "#F3F4F6";
inline constexpr auto Heading = "#FFFFFF";
// Secondary text, captions and helper lines (clean-design secondary #AEB2B9):
// 6.9:1 on Surface, 6.5:1 on Paper, 7.6:1 on Canvas. The old #A6A6A6 on
// #424242 was 4.1:1, under 4.5:1 for 11 px text (C-P3-10).
inline constexpr auto Muted = "#AEB2B9";
// Tertiary text, inactive tab labels (clean-design tertiary): 5.3:1 on Surface.
inline constexpr auto Tertiary = "#979CA3";
// Empty-field hints only, never information: 3.1:1 on Surface.
inline constexpr auto Placeholder = "#6E737B";
// Cannot be used right now. 4.0:1 on Surface; WCAG exempts disabled controls.
inline constexpr auto Disabled = "#80858D";
// Turquoise Dark accent: focus, outlines, checks, checked toggles, the
// selected tool. Kept because it is the brand accent. White on it is only
// 3.75:1, so a filled button uses PrimaryFill instead.
inline constexpr auto Accent = "#22947D";
// Fill of a filled primary button (Create project, Bake selected, Apply,
// Save). White on it is 4.52:1. Only that fill is darker; every other use of
// the turquoise stays Accent (Mattias, 2026-12-01, option B).
inline constexpr auto PrimaryFill = "#1E8570";
inline constexpr auto Selection = "#22947D";
// Turquoise for text and headings on dark: 7.4:1 on Canvas, 6.8:1 on Surface,
// 6.4:1 on Paper. Accent itself is 3.9:1 on Surface, too low for text.
inline constexpr auto AccentText = "#4CC3A9";
inline constexpr auto OnAccent = "#FFFFFF";
inline constexpr auto Warning = "#E3C16E";
inline constexpr auto Error = "#FF3352";
inline constexpr auto ErrorSurface = "#771111";
inline constexpr auto Success = "#8BDC00";
inline constexpr auto AxisX = "#FF3352";
inline constexpr auto AxisY = "#8BDC00";
inline constexpr auto AxisZ = "#2890FF";
inline constexpr auto PlotPurple = "#9B80FF";
inline constexpr auto Black = "#000000";
inline constexpr auto White = "#FFFFFF";
// The 3D viewport is content, not chrome: these keep Turquoise Dark's values.
inline constexpr auto Viewport = "#727272";
inline constexpr auto ViewportEdge = "#404147";
inline constexpr auto Tool = "#34373C";
// Combo box bodies.
inline constexpr auto MenuButton = "#303338";
inline constexpr auto Panel = "#2A2D31";
inline constexpr auto Header = "#2A2D31";
// Property sections no longer sit on a band: a heading is AccentText with a
// hairline under it (clean-design section heading). Kept as the hover fill.
inline constexpr auto SectionHeader = "#303338";
inline constexpr auto SectionTitle = "#4CC3A9";
// Fields you type into (clean-design fill).
inline constexpr auto Input = "#303338";
inline constexpr auto Number = "#303338";
inline constexpr auto ButtonText = "#F3F4F6";
inline constexpr auto ListAlternate = "#232528";
inline constexpr auto Curve = "#303338";
// A selected row or layer: a dark turquoise tint, not the strong accent.
// Text #F3F4F6 on it is 9.9:1, Muted 5.1:1.
inline constexpr auto ListSelection = "#1E433B";
inline constexpr auto SelectionMuted = "#1E433B";
inline constexpr auto ListActive = "#235A4E";
// Visible against panels without being loud: 2.4:1 on Surface.
inline constexpr auto ScrollHandle = "#5C6168";
inline constexpr auto ScrollHover = "#979CA3";
inline constexpr auto Menu = "#2A2D31";
inline constexpr auto MenuBar = "#1F2124";
inline constexpr auto Status = "#1F2124";
inline constexpr auto Tab = "#1F2124";
inline constexpr auto TabText = "#979CA3";
inline constexpr auto ToolbarItem = "#303338";
// Corner radii (clean-design tokens.json "radius"). Controls and list rows 6,
// panels and paper 8, popovers, menus and tooltips 10, checkboxes 4. Circles
// (slider handles, the Fill invert button) are half their own fixed size and
// are not these tokens.
inline constexpr auto Radius = "6px";
inline constexpr int RadiusPx = 6;
inline constexpr auto RadiusRow = "6px";
inline constexpr auto RadiusPaper = "8px";
inline constexpr int RadiusPaperPx = 8;
inline constexpr auto RadiusPopover = "10px";
inline constexpr int RadiusPopoverPx = 10;
inline constexpr int RadiusCheckPx = 4;
// Motion (clean-design motion.md). Hover colour 100 ms, popovers 110 ms in and
// out at once, dialogs 150 ms in and 120 ms out, disclosures 220 ms on the
// critically damped "small" spring. Every animation reads reduce_motion() when
// it starts.
inline constexpr int PopoverInMs = 110;
inline constexpr int DialogInMs = 150;
inline constexpr int DialogOutMs = 120;
inline constexpr int FoldMs = 220;
// Spacing scale in logical pixels. Layouts pick one of these instead of an
// ad-hoc number, so panels line up with each other.
inline constexpr int SpaceTight = 2;
inline constexpr int Space = 4;
inline constexpr int SpaceWide = 6;
inline constexpr int SpaceLoose = 8;
// Between two titled sections in a panel, and between major regions in a
// dialog. Sections are separated by space before they are separated by a line.
inline constexpr int SpaceSection = 12;
inline constexpr int SpaceRegion = 16;
// Small square buttons that sit inside a list row, such as the mesh map remove
// button. Themed padding alone sized those as wide as the text beside them, so
// a row button states its own size and the column it lives in matches.
inline constexpr int RemoveButtonPx = 20;
// Dense control height (ui.md 6.1): the status bar's inner row is 17 px, so its
// notice button and close button use this instead of the 20 px default.
inline constexpr int DenseControlPx = 16;
// Default control height (ui.md 6.1): fields, buttons and spin boxes. The theme's
// stylesheet uses the same 20 px; a control that sets its own height uses this.
inline constexpr int ControlPx = 20;
// The floating scrollbar (OverlayScroll.hh) is this wide; Theme.cc's
// QScrollBar#overlayScrollBar rule uses the same 10 px. A panel under it keeps
// this much clear at its right edge so no field sits beneath the handle.
inline constexpr int OverlayScrollPx = 10;
inline constexpr int RowIconPx = 12;
// The property grid (Critiquito's linjering, 2026-12-01). Every row in
// Properties lands on the same invisible 4 px grid: label at 12, field 100-247,
// pen-pressure button 252-279, all 28 px tall, 8 px between rows and 16 px
// between sections. x is measured from the panel's left edge; the panel's own
// margin is PanelInset, so a row's left margin is LabelLeft - PanelInset. Other
// panels can follow the same grid by reading these instead of their own numbers.
namespace grid {
inline constexpr int kGrid = 4;
inline constexpr int kControlH = 28;
inline constexpr int kControlRadius = 6;
inline constexpr int kBorder = 1;
inline constexpr int kControlInnerRadius = kControlRadius - kBorder;
inline constexpr int kControlPadX = 8;
inline constexpr int kPanelInset = 8;
inline constexpr int kLabelLeft = 12;
inline constexpr int kFieldLeft = 100;
inline constexpr int kFieldWidth = 148;
inline constexpr int kButtonSize = 28;
inline constexpr int kButtonGap = 4;
// A list row that holds a 28 px control: the control plus kButtonGap above and below.
inline constexpr int kListRowH = kControlH + 2 * kButtonGap;
inline constexpr int kRowGap = 8;
inline constexpr int kSectionGap = 16;
inline constexpr int kPreviewRadius = 8;
// Derived: the label column ends one gap before the field column starts, and
// the content column (preview, Save, help text) spans label to field edge.
inline constexpr int kRowInset = kLabelLeft - kPanelInset;
inline constexpr int kLabelWidth = kFieldLeft - kLabelLeft - kButtonGap;
inline constexpr int kContentWidth = kFieldLeft + kFieldWidth - kLabelLeft;
static_assert(kLabelLeft % kGrid == 0 && kFieldLeft % kGrid == 0 && kFieldWidth % kGrid == 0 &&
              kButtonSize % kGrid == 0 && kButtonGap % kGrid == 0 && kControlH % kGrid == 0 &&
              kRowGap % kGrid == 0 && kSectionGap % kGrid == 0,
              "the property grid is a 4 px grid");
// The grid when the panel is wider than its minimum. kMinPanelWidth is the
// Properties scroll viewport at the default inspector (296 px; the 38 px rail is
// not part of it). There every value is the constant above and 16 px stay clear
// right of the button column (17 from its last pixel, x 279): the overlay
// scrollbar's room, label_left + 4.
// Wider, the extra width is shared out in this order, all in 4 px steps:
//   a) side padding, +4 px per kPaddingSpan of extra width, up to kPaddingMax,
//      on the left (label inset) and on the right (clearance) alike;
//   b) the label column, +4 px per kLabelSpan from kLabelPhase on, up to
//      kLabelGrowMax;
//   c) everything else goes to the field, up to kFieldMax. Only beyond that does
//      the spare width stay to the right of the button column.
// So the right clearance is the left padding plus the scrollbar room at every
// width: trailing = label_left + 4, give or take the 0-3 px that do not make a
// 4 px step. A padding step costs 8 px of field and gains 4, so the field holds
// its width for that one 4 px step instead of shrinking (the field never goes
// backwards while the splitter is dragged); the right clearance is 4 px short
// for those 4 px of width. Everything is a multiple of 4 and every member is
// non-decreasing in the width. x is measured from the panel's left edge.
inline constexpr int kMinPanelWidth = 296;
inline constexpr int kPaddingSpan = 32;
// +12 keeps label_left on the spacing scale: 12, 16, 20, 24 (C-P3-25).
inline constexpr int kPaddingMax = 12;
inline constexpr int kLabelSpan = 64;
// Offset from the padding steps, so a label step (cost 4, gain 4) never lands on
// a padding step (cost 8, gain 4).
inline constexpr int kLabelPhase = 16;
inline constexpr int kLabelGrowMax = 16;
inline constexpr int kFieldMax = 480;
struct Responsive {
  int padding;        // growth of the label inset and of the right margin
  // Past the field's maximum the spare width is split: half of it moves every column
  // to the right (the left clearance grows) instead of all of it staying on the right
  // (C-P3-31). 0 while the field still grows, so nothing at or below 592 px moves.
  int shift;
  int label_left;     // x of the labels, kLabelLeft + padding + shift
  int label_width;    // label column, at least kLabelWidth
  int field_left;     // x of the field column
  int field_width;    // kFieldWidth up to kFieldMax
  int button_left;    // x of the 28 px button column
  int line_right;     // x just past the button column: where dividers end
  int trailing;       // width - line_right
  int content_width;  // label edge to field edge: preview, Save, hints
};
namespace detail {
constexpr int steps(int extra, int span, int cap_px)
{
  const int n = extra / span;
  return kGrid * (n < cap_px / kGrid ? n : cap_px / kGrid);
}
// The field that is left when the padding on both sides and the label column
// have taken their share of `extra` (a multiple of 4).
constexpr int field_budget(int extra, int label_extra)
{
  const int f = kFieldWidth + extra - 2 * steps(extra, kPaddingSpan, kPaddingMax) -
                steps(extra + kLabelPhase, kLabelSpan, kLabelGrowMax) - label_extra;
  return f > kFieldWidth ? f : kFieldWidth;
}
}  // namespace detail
// min_label_width is the widest label in the panel; a label wider than the
// grid's column widens the column for every row alike.
constexpr Responsive responsive(int available_width, int min_label_width = kLabelWidth)
{
  const int width = available_width > kMinPanelWidth ? available_width : kMinPanelWidth;
  const int extra = width - kMinPanelWidth;
  const int extra4 = extra - extra % kGrid;
  const int base_label = (min_label_width > kLabelWidth ? min_label_width : kLabelWidth);
  const int label_base = (base_label + kGrid - 1) / kGrid * kGrid;
  // The field is the running maximum of the budget, which is what keeps it from
  // shrinking at a padding step.
  int field = kFieldWidth;
  for (int e = 0; e <= extra4; e += kGrid) {
    const int f = detail::field_budget(e, label_base - kLabelWidth);
    field = f > field ? f : field;
  }
  Responsive r{};
  r.padding = detail::steps(extra4, kPaddingSpan, kPaddingMax);
  const int excess = field > kFieldMax ? field - kFieldMax : 0;
  r.shift = excess / 2 / kGrid * kGrid;
  r.label_left = kLabelLeft + r.padding + r.shift;
  r.label_width = label_base + detail::steps(extra4 + kLabelPhase, kLabelSpan, kLabelGrowMax);
  r.field_left = r.label_left + r.label_width + kButtonGap;
  r.field_width = field < kFieldMax ? field : kFieldMax;
  r.button_left = r.field_left + r.field_width + kButtonGap;
  r.line_right = r.button_left + kButtonSize;
  r.trailing = width - r.line_right;
  r.content_width = r.label_width + kButtonGap + r.field_width;
  return r;
}
static_assert(responsive(kMinPanelWidth).label_left == kLabelLeft &&
              responsive(kMinPanelWidth).field_left == kFieldLeft &&
              responsive(kMinPanelWidth).field_width == kFieldWidth &&
              responsive(kMinPanelWidth).content_width == kContentWidth,
              "the minimum width is today's grid");
// Qt centres a control's text on its line box, and on our fonts that leaves
// the odd pixel above the digits when the spare height is odd: 10 px above and
// 9 below in a 28 px field. The grid wants the odd pixel below (Critiquito
// C-P2-15), so lift the text one pixel then. Measured on the digits' ink, the
// part the eye lines up; a row's label and its field use the same value, so
// they keep one baseline.
inline int cap_lift(const QFont &font, int height)
{
  const int digits = QFontMetrics(font).tightBoundingRect(QStringLiteral("0123456789")).height();
  return (height - digits) % 2 != 0 ? 1 : 0;
}
// A 28 px field in the flat look of the Properties and toolbar controls: Input
// fill, 1 px Border hairline, kControlRadius. Works for combos, line edits, spin
// boxes and buttons. The theme's QSS rule for [flatField="true"] (Theme.cc) states
// min-height and max-height too: any QSS min-/max-height makes QStyleSheetStyle
// overwrite the widget's own minimum/maximum height at polish, so setFixedHeight
// alone left the minimum at the theme's 20 px and the widget at its 22 px size
// hint. Call before the widget is shown.
inline void flat_field(QWidget *widget)
{
  widget->setProperty("flatField", true);
  widget->setFixedHeight(kControlH);
}
// A text button is as wide as its text asks, rounded to the 4 px grid (73 -> 72, 65 -> 64).
inline int snapped_width(int width)
{
  return (width + kGrid / 2) / kGrid * kGrid;
}
inline void snap_button_width(QWidget *button)
{
  button->setFixedWidth(snapped_width(button->sizeHint().width()));
}
// Caps every growing combo, spin box and line edit that is a direct child of `row`
// at `width`, so a QFormLayout of label+field rows ends on the field's right edge
// and not on line_right (C-P3-34). Fixed-width columns (min == max) keep their width.
inline void cap_fields(QWidget *row, int width)
{
  for (QObject *child : row->children()) {
    auto *field = qobject_cast<QWidget *>(child);
    if (!field || !(field->inherits("QComboBox") || field->inherits("QAbstractSpinBox") ||
                    field->inherits("QLineEdit")))
      continue;
    if (field->minimumWidth() == field->maximumWidth())
      continue;
    field->setMaximumWidth(width);
  }
}
}  // namespace grid
inline constexpr int RemoveColumnPx = 28;
// A colour swatch states its own size: a small filled rectangle, which is how
// Krita, Substance Painter and Blender all show a brush colour. A panel-wide
// button with the hex printed on it reads as a button rather than as a colour,
// and cost two lines per colour once its caption is counted.
inline constexpr int SwatchWidthPx = 44;
inline constexpr int SwatchHeightPx = 20;
inline QColor alpha(const char *token, int opacity)
{
  QColor result(token);
  result.setAlpha(opacity);
  return result;
}
inline QString qss(QString source)
{
  source.replace("@Viewport@", QLatin1String(Viewport));
  source.replace("@ViewportEdge@", QLatin1String(ViewportEdge));
  source.replace("@Tool@", QLatin1String(Tool));
  source.replace("@MenuButton@", QLatin1String(MenuButton));
  source.replace("@Canvas@", QLatin1String(Canvas));
  source.replace("@Surface@", QLatin1String(Surface));
  source.replace("@Raised@", QLatin1String(Raised));
  source.replace("@Hover@", QLatin1String(Hover));
  source.replace("@Border@", QLatin1String(Border));
  source.replace("@Separator@", QLatin1String(Separator));
  source.replace("@Text@", QLatin1String(Text));
  source.replace("@Heading@", QLatin1String(Heading));
  source.replace("@Muted@", QLatin1String(Muted));
  source.replace("@Disabled@", QLatin1String(Disabled));
  source.replace("@Accent@", QLatin1String(Accent));
  source.replace("@PrimaryFill@", QLatin1String(PrimaryFill));
  source.replace("@Selection@", QLatin1String(Selection));
  source.replace("@OnAccent@", QLatin1String(OnAccent));
  source.replace("@Warning@", QLatin1String(Warning));
  source.replace("@Error@", QLatin1String(Error));
  source.replace("@ErrorSurface@", QLatin1String(ErrorSurface));
  source.replace("@Success@", QLatin1String(Success));
  source.replace("@AxisX@", QLatin1String(AxisX));
  source.replace("@AxisY@", QLatin1String(AxisY));
  source.replace("@AxisZ@", QLatin1String(AxisZ));
  source.replace("@PlotPurple@", QLatin1String(PlotPurple));
  source.replace("@Black@", QLatin1String(Black));
  source.replace("@White@", QLatin1String(White));
  source.replace("@Panel@", QLatin1String(Panel));
  source.replace("@SectionHeader@", QLatin1String(SectionHeader));
  source.replace("@SectionTitle@", QLatin1String(SectionTitle));
  source.replace("@Header@", QLatin1String(Header));
  source.replace("@Input@", QLatin1String(Input));
  source.replace("@Number@", QLatin1String(Number));
  source.replace("@ButtonText@", QLatin1String(ButtonText));
  source.replace("@ListAlternate@", QLatin1String(ListAlternate));
  source.replace("@Curve@", QLatin1String(Curve));
  source.replace("@ListSelection@", QLatin1String(ListSelection));
  source.replace("@ListActive@", QLatin1String(ListActive));
  source.replace("@ScrollHandle@", QLatin1String(ScrollHandle));
  source.replace("@ScrollHover@", QLatin1String(ScrollHover));
  source.replace("@Menu@", QLatin1String(Menu));
  source.replace("@MenuBar@", QLatin1String(MenuBar));
  source.replace("@Status@", QLatin1String(Status));
  source.replace("@Tab@", QLatin1String(Tab));
  source.replace("@TabText@", QLatin1String(TabText));
  source.replace("@ToolbarItem@", QLatin1String(ToolbarItem));
  source.replace("@Recessed@", QLatin1String(Recessed));
  source.replace("@Paper@", QLatin1String(Paper));
  source.replace("@LineStrong@", QLatin1String(LineStrong));
  source.replace("@Tertiary@", QLatin1String(Tertiary));
  source.replace("@Placeholder@", QLatin1String(Placeholder));
  source.replace("@AccentText@", QLatin1String(AccentText));
  source.replace("@SelectionMuted@", QLatin1String(SelectionMuted));
  source.replace("@RadiusRow@", QLatin1String(RadiusRow));
  source.replace("@RadiusPaper@", QLatin1String(RadiusPaper));
  source.replace("@RadiusPopover@", QLatin1String(RadiusPopover));
  source.replace("@Radius@", QLatin1String(Radius));
  return source;
}
QPalette palette();
void apply(QApplication &app);
}  // namespace bts::theme
