#ifndef WHOT_GAME_GAME_ENGINE_HPP
#define WHOT_GAME_GAME_ENGINE_HPP

#include "Game/GameState.hpp"
#include "Game/ActionTypes.hpp"
#include "Game/RuleEngine.hpp"
#include "Game/TurnManager.hpp"
#include <memory>

namespace whot::game {

class GameEngine {
public:
    explicit GameEngine(std::unique_ptr<GameState> state);
    
    // Game flow
    void startGame();
    void startNewRound();
    ActionResult processAction(const GameAction& action);
    void endGame();
    
    // State access
    GameState* getState();
    const GameState* getState() const;
    
    // Validation
    bool isValidAction(const GameAction& action) const;
    /// Empty when the action is allowed, otherwise a short reason for the player.
    std::string actionError(const GameAction& action) const;
    std::vector<ActionType> getValidActionsForCurrentPlayer() const;
    
    // Game queries
    bool isGameActive() const;
    std::vector<std::string> getWinners() const;
    
private:
    std::unique_ptr<GameState> state_;
    std::unique_ptr<RuleEngine> ruleEngine_;
    std::unique_ptr<TurnManager> turnManager_;
    
    // Action handlers
    ActionResult handlePlayCard(const GameAction& action);
    ActionResult handleDrawCard(const GameAction& action);
    ActionResult handleDeclaration(const GameAction& action);
    
    // Special card execution
    void executeSpecialCard(const core::Card& card, core::Player* player,
                            std::optional<core::Suit> chosenSuit = std::nullopt);
    
    // Validation helpers
    bool validateCardPlay(const core::Player* player, 
                          const core::Card& card) const;
};

} // namespace whot::game

#endif // WHOT_GAME_GAME_ENGINE_HPP
