#pragma once

#include <cstddef>
#include <string>
#include <string_view>

// Another level is opened by starting the editor anew in the same process (docs/welteditor.md, "Welt wechseln"): the
// window is closed, everything is torn down as at the end, and the program is run again with the other level. So the
// level is read with the mounted folders as they are then, the output folder with what was just saved among them, and
// nothing of the level before is left in caches of the renderer or the resources.
class Restart final {
  public:
    // `resume`: what the view shows after the start (WorldEditor::resume); `scriptPos`: where a test script goes on
    static void request(std::string_view level, std::string_view resume, size_t scriptPos);
    static bool isPending();
    // after everything is torn down; comes back only if the program could not be started
    static void run(int argc, const char** argv);
  };
