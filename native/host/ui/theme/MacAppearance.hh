// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
namespace bts::theme {
// Forces the process, including native title bars, onto Dark Aqua.
void force_macos_dark_appearance();
// System Settings > Accessibility > Display > Reduce motion.
bool macos_reduce_motion();
// Notes when Escape and Cmd+N go down, before anything handles them, so a
// window opened by Cmd+N can tell that Escape was pressed while it was being
// built. Times are seconds since boot, the clock of macos_now().
void macos_watch_keys();
double macos_now();
double macos_last_escape();
double macos_last_command_n();
// While set, an Escape key-down calls `hook(context)` and is not delivered
// further. Pass nullptr to clear.
void macos_set_escape_hook(void (*hook)(void *), void *context);
}
