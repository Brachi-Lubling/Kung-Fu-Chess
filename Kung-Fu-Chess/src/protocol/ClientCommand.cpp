#include "protocol/ClientCommand.h"

#include <optional>
#include <stdexcept>

#include "protocol/Command.h"
#include "engine/Controller.h"

void ClientCommand::apply(Controller& controller, const std::string& line, Color acting_color) {
    std::optional<Command> cmd = Command::from_line(line);
    if (!cmd.has_value()) {
        return;
    }

    try {
        switch (cmd->kind()) {
            case Command::Kind::click:
                controller.click(*cmd->cell(), acting_color);
                break;
            case Command::Kind::jump:
                controller.jump(*cmd->cell(), acting_color);
                break;
            case Command::Kind::deselect:
                controller.deselect(acting_color);
                break;
        }
    } catch (const std::out_of_range&) {
        // A cell outside the board (e.g. "click 9999 9999") is malformed
        // untrusted input, same ignore policy as a non-numeric argument.
    }
}
