// More than 60 frames a second in the game. Two things hold it: Flash itself draws at most 60, and the game asks for 60 when it starts.
// Both are changed only in this program's memory, the file and the game stay as they are.
#pragma once
#include <windows.h>

namespace frameRate {
bool prepare(HMODULE flash);  // Call before the first player is made. False if it's another version of Flash, then nothing is changed.
void follow(HWND gameWindow); // The player in this window gets the chosen rate, others keep their own. Null when the game closes.
// The window Flash made in the game's window, right after it's made. The other function is what the program does with a message.
void watch(HWND flash, void (*handle)(MSG&));
void choose(int rate);        // Also while the game runs. 60 is as the game wants it.
}
