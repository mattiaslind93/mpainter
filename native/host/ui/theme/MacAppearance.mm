// SPDX-License-Identifier: GPL-3.0-or-later
#include "MacAppearance.hh"
#import <AppKit/AppKit.h>

namespace bts::theme {
void force_macos_dark_appearance()
{
  @autoreleasepool {
    NSApp.appearance = [NSAppearance appearanceNamed:NSAppearanceNameDarkAqua];
  }
}
}
