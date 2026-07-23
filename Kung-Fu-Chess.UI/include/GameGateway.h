#pragma once

class Command;

// Strategy interface: where a UI-built Command goes next. Local play and future
// networked play share this one seam -- the UI never knows or cares which it is.
class GameGateway {
public:
    virtual ~GameGateway() = default;

    virtual void send(const Command& command) = 0;
};
