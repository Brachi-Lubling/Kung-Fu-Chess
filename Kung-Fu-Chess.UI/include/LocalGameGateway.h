#pragma once

#include "GameGateway.h"

class Controller;

// GameGateway for local play: round-trips the Command through the same
// Command::to_line() / ClientCommand::apply wire path a networked gateway would use,
// so local and networked play share one dispatcher.
class LocalGameGateway : public GameGateway {
public:
    explicit LocalGameGateway(Controller& controller);

    void send(const Command& command) override;

private:
    Controller& controller_;
};
