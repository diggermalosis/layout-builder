#pragma once

// Pure C++ layout generator. It has NO dependency on Geode / Cocos so it can be
// unit-tested and previewed on the command line (see tools/preview.cpp).

#include <cstdint>
#include <string>
#include <vector>

namespace lb {

enum class Difficulty { Easy = 0, Normal, Hard, Harder, Insane };
enum class ModeSet { CubeOnly = 0, CubeShip, Classic, Everything };

struct Settings {
    Difficulty difficulty = Difficulty::Normal;
    ModeSet modes = ModeSet::Classic;
    int lengthBlocks = 500;   // approximate length of the layout in 30-unit blocks
    uint32_t seed = 12345;    // same seed + same settings => same layout
    float startX = 0.f;       // world X (in editor units) where the layout begins
};

struct Placement {
    int id;          // GD object ID
    float x;         // editor X
    float y;         // editor Y
    float rotation;  // degrees
};

struct Result {
    std::vector<Placement> objects;
    std::vector<std::string> sections;  // human readable section log
    int columns = 0;                    // total length in blocks
};

Result generate(Settings const& settings);

char const* difficultyName(Difficulty d);
char const* modeSetName(ModeSet m);

} // namespace lb
