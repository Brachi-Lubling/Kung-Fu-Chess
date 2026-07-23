#include "CommandProcessor.h"

#include <optional>
#include <stdexcept>
#include <vector>

#include "Command.h"
#include "Controller.h"
#include "TokenUtils.h"

CommandProcessor::CommandProcessor(Controller& controller, std::ostream& out) : controller_(controller), out_(out) {}

void CommandProcessor::run_line(const std::string& line) {
    std::vector<std::string> tokens = TokenUtils::tokenize(line);
    if (tokens.empty()) {
        return;
    }

    if (tokens[0] == "wait" && tokens.size() == 2) {
        try {
            controller_.wait(std::stoi(tokens[1]));
        } catch (const std::exception&) {
            // Malformed numeric argument (e.g. "wait a") is ignored.
        }
        return;
    }

    if (tokens[0] == "print" && tokens.size() == 2 && tokens[1] == "board") {
        controller_.print(out_);
        return;
    }

    std::optional<Command> cmd = Command::from_line(line);
    if (!cmd.has_value()) {
        return;
    }

    try {
        switch (cmd->kind()) {
            case Command::Kind::click:
                controller_.click(*cmd->cell());
                break;
            case Command::Kind::jump:
                controller_.jump(*cmd->cell());
                break;
            case Command::Kind::deselect:
                controller_.deselect();
                break;
        }
    } catch (const std::out_of_range&) {
        // A cell outside the board is malformed input, same ignore policy as anything else here.
    }
}
