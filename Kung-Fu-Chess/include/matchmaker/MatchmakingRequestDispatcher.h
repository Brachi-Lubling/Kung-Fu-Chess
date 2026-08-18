#pragma once

#include <string>

class Matchmaker;

class MatchmakingRequestDispatcher {
public:
    static std::string dispatch(Matchmaker& matchmaker, const std::string& payload);
};
