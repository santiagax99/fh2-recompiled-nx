/**
 * @file        rex/ui/overlay/achievement_notification.h
 * @brief       Replaceable achievement notification dialog interface.
 *
 * @copyright   Copyright (c) 2026 Rien Gupta <rgupta9@scu.edu>
 *              All rights reserved.
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */
#pragma once

#include <functional>

#include <rex/system/achievement_manager.h>
#include <rex/ui/imgui_dialog.h>

namespace rex::ui {

class AchievementNotificationDialog : public ImGuiDialog {
 public:
  ~AchievementNotificationDialog() override = default;

  // Thread-safe implementations may receive events from guest threads.
  virtual void Push(const rex::system::AchievementEvent& event) = 0;

  // While any dialog exists the presenter paints from the UI thread, which costs frame rate for as long as it
  // lives. So the owner destroys this one when it has nothing left to show: the dialog calls on_idle from its
  // draw on the UI thread, and the owner checks Idle() again before it deletes.
  std::function<void()> on_idle;
  virtual bool Idle() { return false; }

 protected:
  explicit AchievementNotificationDialog(ImGuiDrawer* drawer) : ImGuiDialog(drawer) {}
};

}  // namespace rex::ui
