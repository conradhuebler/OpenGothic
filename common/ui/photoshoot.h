#pragma once

#include <Tempest/Point>

#include <memory>
#include <string>
#include <vector>

// Takes pictures of a scene described in a text file and ends the game: for the loading pictures a mod
// makes on the player's own machine. Active only with the environment variable OG_PHOTO=<scene file>,
// pictures go to OG_PHOTO_OUT. See docs/mod-api.md.
//
// One command per line, places are "<way point> <right> <up> <forward>" in cm as the way point faces:
//   time <hour> <minute>            weather <-1..5>
//   hero <place>                    the hero, out of the picture; he can not die
//   view <name> <place> <place>     camera and what it looks at; several views give variants
//   fire <id> <place> <size 1..3>   object <id> <visual> <place> <yaw> <flags>
//   npc <instance> <way point> <goal way point or -> <torch 0|1>
//   at <seconds> [seconds ...]      when the pictures are taken, after the scene is set up
class Photoshoot {
  public:
    static std::unique_ptr<Photoshoot> fromEnvironment();

    // moves the scene on and the camera into place; the file name of a picture to take now, or empty
    std::string tick(uint64_t dt);
    bool        isDone() const { return done; }
    // the camera is held by the pictures from now on
    bool        holdsCamera() const { return ready; }

  private:
    struct Spot {
      std::string point;
      int         right = 0, up = 0, forward = 0;
      };
    struct View {
      std::string name;
      Spot        camera, target;
      };

    Photoshoot() = default;
    void setup();

    std::vector<std::string> lines;
    std::vector<View>        views;
    std::vector<float>       times;
    Spot                     hero;
    std::string              folder, scene;
    uint64_t                 elapsed = 0, settle = 0;
    size_t                   nextTime = 0, nextView = 0;
    bool                     ready = false, done = false;
  };
