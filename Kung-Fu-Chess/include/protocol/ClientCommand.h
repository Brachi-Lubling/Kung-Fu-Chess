#pragma once

#include <string>

#include "board/Types.h"

class Controller;

// Thin adapter from a wire line to a Controller call: parses via Command::from_line and
// dispatches click/jump/deselect. Untrusted network input (GameServer's inbound channel);
// silently ignores malformed/unknown lines and out-of-board cells, matching
// Command::from_line's own ignore-malformed-input policy. acting_color is whose
// selection the command applies to; the wire line itself carries no color.
class ClientCommand {
public:
    static void apply(Controller& controller, const std::string& line, Color acting_color);
};
