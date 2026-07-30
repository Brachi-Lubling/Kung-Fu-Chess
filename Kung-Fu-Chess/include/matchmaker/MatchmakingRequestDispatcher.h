#pragma once

#include <string>

class Matchmaker;

// kfc_matchmaker's request handler: decodes one RPC payload as a MatchmakingQuery and
// encodes the Matchmaker call's outcome back onto the wire. Mirrors
// AccountRequestDispatcher's shape exactly -- the one place this mapping lives, so
// kfc_matchmaker's main.cpp and any test exercising the same dispatch logic can't drift
// apart.
class MatchmakingRequestDispatcher {
public:
    static std::string dispatch(Matchmaker& matchmaker, const std::string& payload);
};
