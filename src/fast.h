// Faster replacements for the parts of Flash that hold the game back. frame_rate.cpp leads single calls in Flash to them.
#pragma once
#include <windows.h>

struct FastTools {
    BYTE* flash;
    DWORD (WINAPI* milliseconds)();
    BOOL (WINAPI* counter)(LARGE_INTEGER*);
    long long perSecond, secret;
    void* game;          // The player of the game, others keep their usual flat layer
    bool flatLayerLess;
    BOOL (WINAPI* signal)(HANDLE);
    void* createPicture; // The usual CreateAdditionalSwapChain of Direct3D
    static const int SEEN = 1 << 20;
    unsigned long long* seen; // What's known about the game's clips, by their place on the list
};
extern volatile FastTools fastTools;
int fastTimer(void* object);                 // For getTimer
void** fastFirstClip(void** walk, void** out); // The first movie clip in the frame's walk
void** fastNextClip(void** walk, void** out); // The next one
bool fastMouse(BYTE* player, int what, bool drawNow); // Tells the clips about the mouse
void** fastNextForMouse(void** walk, void** out); // The next clip that may want to know
bool fastQueue(BYTE* queue);                  // Something for the drawing thread
void fastSignal(void* event);                 // Wakes up the drawing thread
bool fastWait(void* event, DWORD ms);         // Waits for the drawing thread
long fastCreatePicture(void* device, unsigned* settings, void** out); // Doesn't wait for the monitor
int fastFlatLayer(void* renderer, void* areas); // Which areas of the flat layer (windows, texts) to draw again
void fastPurge(unsigned* pool);              // Throws away what wasn't used for long
void fastLastWait(BYTE* queue);              // Before the drawing thread's queue is deleted
void fastNoPause(unsigned ticks);            // Instead of waiting a random moment
void* fastStack();                           // Where the stack of this thread begins
