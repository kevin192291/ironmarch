#pragma once
// Puts the game in the desktop's application menu, with the same icon its window has.

namespace im {

class Art;

// Writes ironmarch.desktop and its icons to the user's own data folder (~/.local/share), pointing at the
// program that is running. Doing it again replaces them. False if a file could not be written.
bool installDesktopEntry(const Art& art);

}  // namespace im
