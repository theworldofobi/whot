#include <gtest/gtest.h>
#include "Game/GameEngine.hpp"
#include "Game/GameState.hpp"
#include "TestHelpers.hpp"

namespace whot::game {

using namespace whot::test;

TEST(TestGameEngine, StartGameStartNewRound) {
    auto state = makeGameStateWithPlayers(2);
    GameEngine engine(std::move(state));
    engine.startGame();
    engine.startNewRound();
    ASSERT_NE(engine.getState(), nullptr);
    EXPECT_EQ(engine.getState()->getPhase(), GamePhase::IN_PROGRESS);
}

TEST(TestGameEngine, ProcessAction_InvalidPlayerId) {
    auto state = makeGameStateWithPlayers(2);
    GameEngine engine(std::move(state));
    engine.startNewRound();
    GameAction action;
    action.type = ActionType::PLAY_CARD;
    action.playerId = "wrong-player";
    action.cardIndex = 0;
    ActionResult r = engine.processAction(action);
    EXPECT_FALSE(r.success);
}

TEST(TestGameEngine, ProcessAction_InvalidCardIndex) {
    auto state = makeGameStateWithPlayers(1);
    GameEngine engine(std::move(state));
    engine.startNewRound();
    GameAction action;
    action.type = ActionType::PLAY_CARD;
    action.playerId = engine.getState()->getCurrentPlayer()->getId();
    action.cardIndex = 99;
    ActionResult r = engine.processAction(action);
    EXPECT_FALSE(r.success);
}

TEST(TestGameEngine, ProcessAction_UnhandledType_ReturnsFailure) {
    auto state = makeGameStateWithPlayers(1);
    GameEngine engine(std::move(state));
    engine.startNewRound();
    GameAction action;
    action.type = ActionType::FORFEIT_TURN;
    action.playerId = engine.getState()->getCurrentPlayer()->getId();
    ActionResult r = engine.processAction(action);
    EXPECT_FALSE(r.success);
}

TEST(TestGameEngine, IsValidAction_WrongPlayer_ReturnsFalse) {
    auto state = makeGameStateWithPlayers(2);
    GameEngine engine(std::move(state));
    engine.startNewRound();
    GameAction bad;
    bad.type = ActionType::DRAW_CARD;
    bad.playerId = "wrong-player-id";
    EXPECT_FALSE(engine.isValidAction(bad));
}

TEST(TestGameEngine, GetValidActionsForCurrentPlayer_NonEmpty) {
    auto state = makeGameStateWithPlayers(2);
    GameEngine engine(std::move(state));
    engine.startNewRound();
    auto actions = engine.getValidActionsForCurrentPlayer();
    EXPECT_FALSE(actions.empty());
}

TEST(TestGameEngine, EventCallback) {
    auto state = makeGameStateWithPlayers(1);
    GameEngine engine(std::move(state));
    bool fired = false;
    engine.registerEventCallback("round_started", [&fired](const std::string&, const std::string&) { fired = true; });
    engine.startNewRound();
    EXPECT_TRUE(fired);
}

// Regression: playing a Whot card must actually demand the chosen suit, so the
// next player can play a card matching it even though the call card itself
// (now the Whot card) matches no real suit or number.
TEST(TestGameEngine, PlayWhotCard_AppliesChosenSuit_ForNextPlay) {
    auto state = makeGameStateWithPlayers(2);
    GameEngine engine(std::move(state));
    engine.startNewRound();

    GameState* st = engine.getState();
    core::Player* current = st->getCurrentPlayer();
    ASSERT_NE(current, nullptr);

    current->getHand().addCard(std::make_unique<core::Card>(core::Suit::WHOT, core::CardValue::TWENTY));
    size_t whotIndex = current->getHand().size() - 1;
    st->setCallCard(std::make_unique<core::Card>(core::Suit::CIRCLE, core::CardValue::THREE));

    GameAction action;
    action.type = ActionType::PLAY_CARD;
    action.playerId = current->getId();
    action.cardIndex = whotIndex;
    action.chosenSuit = core::Suit::BLOCK;

    ActionResult r = engine.processAction(action);
    ASSERT_TRUE(r.success);
    ASSERT_TRUE(st->getDemandedSuit().has_value());
    EXPECT_EQ(*st->getDemandedSuit(), core::Suit::BLOCK);

    core::Player* next = st->getCurrentPlayer();
    ASSERT_NE(next, nullptr);
    ASSERT_NE(next->getId(), current->getId());
    next->getHand().addCard(std::make_unique<core::Card>(core::Suit::BLOCK, core::CardValue::ELEVEN));
    size_t blockIndex = next->getHand().size() - 1;

    GameAction action2;
    action2.type = ActionType::PLAY_CARD;
    action2.playerId = next->getId();
    action2.cardIndex = blockIndex;
    ActionResult r2 = engine.processAction(action2);
    EXPECT_TRUE(r2.success) << r2.message;
}

} // namespace whot::game
