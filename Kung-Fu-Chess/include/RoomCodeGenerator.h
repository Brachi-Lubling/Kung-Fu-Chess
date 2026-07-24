#pragma once

#include <string>

// Stateless generator for human-typeable room codes (used by a spectator to join a
// specific match).
class RoomCodeGenerator {
public:
    // A 6-character code drawn from an alphabet that excludes visually-ambiguous
    // characters (0/O, 1/I/L): digits 2-9 plus uppercase A-Z minus I, L, O (31 symbols).
    static std::string generate();
};
