#include "../../include/Game/TurnManager.hpp"

namespace whot::game {

TurnManager::TurnManager(GameState* state) : state_(state) {}

void TurnManager::endTurn() {
    if (state_) state_->advanceTurn();
}

std::string TurnManager::getCurrentPlayerId() const {
    const core::Player* p = state_ ? state_->getCurrentPlayer() : nullptr;
    return p ? p->getId() : "";
}

bool TurnManager::isPlayerTurn(const std::string& playerId) const {
    return getCurrentPlayerId() == playerId;
}

} // namespace whot::game
