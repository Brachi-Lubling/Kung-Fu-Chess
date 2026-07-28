#pragma once

class AccountStore;
class GameRoom;

class GameRatingUpdater {
public:
    static void apply(GameRoom& room, AccountStore& accounts);
};
