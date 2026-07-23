#include "ClientCommand.h"

#include <optional>
#include <stdexcept>

#include "Command.h"
#include "Controller.h"

void ClientCommand::apply(Controller& controller, const std::string& line) {
    std::optional<Command> cmd = Command::from_line(line);
    if (!cmd.has_value()) {
        return;
    }

    try {
        switch (cmd->kind()) {
            case Command::Kind::click:
                controller.click(*cmd->cell());
                break;
            case Command::Kind::jump:
                controller.jump(*cmd->cell());
                break;
            case Command::Kind::deselect:
                controller.deselect();
                break;
        }
    } catch (const std::out_of_range&) {
        // A cell outside the board (e.g. "click 9999 9999") is malformed
        // untrusted input, same ignore policy as a non-numeric argument.
    }
}
