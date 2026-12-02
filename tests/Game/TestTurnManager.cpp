#include <gtest/gtest.h>
#include "Game/GameState.hpp"
#include "Game/TurnManager.hpp"
#include "TestHelpers.hpp"

namespace whot::game {

using namespace whot::test;

TEST(TestTurnManager, EndTurnAdvancesToNextPlayer) {
    auto state = makeGameStateWithPlayers(2);
    state->startRound();
    TurnManager tm(state.get());
    std::string first = tm.getCurrentPlayerId();
    EXPECT_FALSE(first.empty());
    tm.endTurn();
    EXPECT_NE(tm.getCurrentPlayerId(), first);
}

TEST(TestTurnManager, GetCurrentPlayerId_NoPlayers) {
    GameConfig cfg;
    GameState state(cfg);
    state.initialize();
    TurnManager tm(&state);
    EXPECT_TRUE(tm.getCurrentPlayerId().empty());
}

TEST(TestTurnManager, IsPlayerTurn) {
    auto state = makeGameStateWithPlayers(2);
    state->startRound();
    TurnManager tm(state.get());
    std::string current = tm.getCurrentPlayerId();
    EXPECT_TRUE(tm.isPlayerTurn(current));
    EXPECT_FALSE(tm.isPlayerTurn("wrong-id"));
}

} // namespace whot::game
