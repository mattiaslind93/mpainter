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
bool macos_reduce_motion()
{
  @autoreleasepool {
    return NSWorkspace.sharedWorkspace.accessibilityDisplayShouldReduceMotion;
  }
}
namespace {
double last_escape = -1;
double last_command_n = -1;
void (*escape_hook)(void *) = nullptr;
void *escape_context = nullptr;
}
void macos_set_escape_hook(void (*hook)(void *), void *context)
{
  escape_hook = hook;
  escape_context = context;
}
void macos_watch_keys()
{
  static id monitor = nil;
  if (monitor)
    return;
  monitor = [NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown
                                                  handler:^NSEvent *(NSEvent *event) {
                                                    if (event.keyCode == 53) {
                                                      last_escape = event.timestamp;
                                                      if (escape_hook) {
                                                        escape_hook(escape_context);
                                                        return nil;
                                                      }
                                                    }
                                                    else if (event.keyCode == 45 &&
                                                             (event.modifierFlags & NSEventModifierFlagCommand))
                                                      last_command_n = event.timestamp;
                                                    return event;
                                                  }];
  [monitor retain];
}
double macos_now()
{
  return NSProcessInfo.processInfo.systemUptime;
}
double macos_last_escape()
{
  return last_escape;
}
double macos_last_command_n()
{
  return last_command_n;
}
}
