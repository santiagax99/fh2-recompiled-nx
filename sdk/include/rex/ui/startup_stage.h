/**
 * The line of text shown in the middle of the window while the app starts ("Reading game files..."), so a
 * long start is not a black screen. ReXApp sets the stages. The app's renderer clears it at the first game
 * frame.
 */
#pragma once

#include <string_view>

namespace rex::ui {

// Sets the line; an empty text removes it. Callable from any thread: the line changes at the next paint.
void SetStartupStage(std::string_view text);

}  // namespace rex::ui
