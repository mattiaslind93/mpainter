// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QSize>

class QDialog;
class QScrollArea;

namespace bts {

// How small the user may make a dialog whose form lives in a scroll area.
enum class FormMinimum {
  // Never smaller than the whole form, as long as the screen has room for it.
  // The form only scrolls when the screen itself is too short.
  WholeForm,
  // A useful part of the form stays visible; the rest scrolls.
  UsefulPart,
};

// Sizes a dialog whose form lives in a scroll area so the whole form is visible when the
// screen allows it. The dialog opens at least at `preferred`, grows to the form's full size,
// and stays inside the available screen area less an 80 px margin, where the form scrolls
// vertically instead. The scroll area never gets narrower than the form, so nothing is cut
// off at the side, and room for the vertical scroll bar is kept free so the form does not
// shift sideways when the bar appears. Later layout changes in the form, such as an
// expanded section, resize the dialog to follow the form within the same screen limit,
// unless the user has resized it by hand, in which case it only grows. Sizes are logical
// pixels, so display scaling applies.
void fit_dialog_to_scroll_content(QDialog &dialog,
                                  QScrollArea &scroll,
                                  QSize preferred,
                                  FormMinimum minimum = FormMinimum::UsefulPart);

// The size `fit_dialog_to_scroll_content` gives the dialog for its current content and
// screen. Exposed for tests.
QSize scroll_dialog_target_size(QDialog &dialog, QScrollArea &scroll, QSize preferred);

}  // namespace bts
