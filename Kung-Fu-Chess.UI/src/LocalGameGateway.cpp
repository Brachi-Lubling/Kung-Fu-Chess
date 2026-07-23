#include "LocalGameGateway.h"

#include "ClientCommand.h"
#include "Command.h"

LocalGameGateway::LocalGameGateway(Controller& controller) : controller_(controller) {
}

void LocalGameGateway::send(const Command& command) {
    ClientCommand::apply(controller_, command.to_line());
}
