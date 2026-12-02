// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <QIcon>
namespace bts {
enum class Glyph {
  Brush,
  Eraser,
  Projection,
  Smudge,
  Fill,
  Clone,
  Path,
  Picker,
  Folder,
  Mask,
  Trash,
  Settings,
  History,
  Material,
  Console,
  Shelf,
  Reset,
  Close,
  Plus,
  Undo,
  Redo,
  Filter,
  View,
  // Drawn marks for the toolbar buttons that used to carry a bare text
  // character. A glyph at icon size reads at a glance; "⋈" and "◩" did not.
  Symmetry,
  SymmetryManipulator,
  HideExcluded,
  LazyMouse,
  More,
  Swap,
  // File dialog navigation, in place of Qt's stock green arrows.
  Back,
  Forward,
  Up,
  NewFolder,
  // A triangle with an exclamation mark, drawn in the Warning colour.
  Warning,
};

// Draws the glyph as a 16 x 16 line icon in the theme's text colour, with a
// muted variant for the disabled mode.
QIcon icon(Glyph glyph);
}  // namespace bts
