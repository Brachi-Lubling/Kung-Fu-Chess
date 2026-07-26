#pragma once

class Command;

class GameGateway {
public:
    virtual ~GameGateway() = default;

    virtual void send(const Command& command) = 0;
};
