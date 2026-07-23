#pragma once

#include <string>

class Controller;

// Thin adapter from a wire line to a Controller call: parses via Command::from_line and
// dispatches click/jump/deselect. Untrusted network input (GameServer's inbound channel);
// silently ignores malformed/unknown lines and out-of-board cells, same policy as
// CommandProcessor, but has no reply channel and no "wait"/"print".
class ClientCommand {
public:
    static void apply(Controller& controller, const std::string& line);
};
