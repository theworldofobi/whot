#ifndef WHOT_GAME_TURN_MANAGER_HPP
#define WHOT_GAME_TURN_MANAGER_HPP

#include "Game/GameState.hpp"
#include <string>

namespace whot::game {

class TurnManager {
public:
    explicit TurnManager(GameState* state);

    void endTurn();
    std::string getCurrentPlayerId() const;
    bool isPlayerTurn(const std::string& playerId) const;

private:
    GameState* state_;
};

} // namespace whot::game

#endif // WHOT_GAME_TURN_MANAGER_HPP
