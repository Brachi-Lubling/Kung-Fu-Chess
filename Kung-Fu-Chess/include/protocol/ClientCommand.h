#pragma once

#include <string>

#include "board/Types.h"

class Controller;

class ClientCommand {
public:
    static void apply(Controller& controller, const std::string& line, Color acting_color);
};
