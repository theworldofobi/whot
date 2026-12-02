#include <gtest/gtest.h>
#include "Game/GameEngine.hpp"
#include "Game/GameState.hpp"
#include "AI/AIPlayer.hpp"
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

namespace {
GameAction play(const core::Player* p, size_t idx) {
    GameAction a;
    a.type = ActionType::PLAY_CARD;
    a.playerId = p->getId();
    a.cardIndex = idx;
    return a;
}
size_t give(core::Player* p, core::Suit s, core::CardValue v) {
    p->getHand().addCard(std::make_unique<core::Card>(s, v));
    return p->getHand().size() - 1;
}
} // namespace

// Regression (audit #1): a bot facing a demanded suit must play a card of that suit, not try to draw.
TEST(TestGameEngine, Bot_PlaysDemandedSuit) {
    auto state = makeGameStateWithPlayers(2);
    GameEngine engine(std::move(state));
    engine.startNewRound();
    GameState* st = engine.getState();
    core::Player* cur = st->getCurrentPlayer();
    while (cur->getHand().size() > 0) cur->getHand().playCard(0);
    give(cur, core::Suit::CIRCLE, core::CardValue::THREE);
    size_t tri = give(cur, core::Suit::TRIANGLE, core::CardValue::SEVEN);
    st->setCallCard(std::make_unique<core::Card>(core::Suit::WHOT, core::CardValue::TWENTY));
    st->setDemandedSuit(core::Suit::TRIANGLE);

    ai::AIPlayer bot(cur->getId(), "Bot", ai::DifficultyLevel::EASY);
    GameAction a = bot.decideAction(*st);
    ASSERT_EQ(a.type, ActionType::PLAY_CARD);
    EXPECT_EQ(a.cardIndex.value(), tri);
    EXPECT_TRUE(engine.processAction(a).success);
}

// Regression (audit #2): a pending Pick Two can only be answered with a 2 (or by drawing).
TEST(TestGameEngine, PickTwo_OnlyATwoDefends) {
    auto state = makeGameStateWithPlayers(2);
    GameEngine engine(std::move(state));
    engine.startNewRound();
    GameState* st = engine.getState();
    core::Player* cur = st->getCurrentPlayer();
    st->setCallCard(std::make_unique<core::Card>(core::Suit::CIRCLE, core::CardValue::TWO));
    st->setActivePickCount(2);
    size_t circle4 = give(cur, core::Suit::CIRCLE, core::CardValue::FOUR);
    ActionResult bad = engine.processAction(play(cur, circle4));
    EXPECT_FALSE(bad.success);
    EXPECT_EQ(bad.message, "Must play a 2 or draw");
    size_t star2 = give(cur, core::Suit::STAR, core::CardValue::TWO);
    EXPECT_TRUE(engine.processAction(play(cur, star2)).success);
    EXPECT_EQ(st->getActivePickCount(), 4);
}

// Holding a 2 does not let you draw just one card to escape a Pick Two.
TEST(TestGameEngine, PickTwo_DrawTakesFullPenalty) {
    auto state = makeGameStateWithPlayers(2);
    GameEngine engine(std::move(state));
    engine.startNewRound();
    GameState* st = engine.getState();
    core::Player* cur = st->getCurrentPlayer();
    st->setCallCard(std::make_unique<core::Card>(core::Suit::CIRCLE, core::CardValue::TWO));
    st->setActivePickCount(2);
    give(cur, core::Suit::STAR, core::CardValue::TWO);
    size_t before = cur->getHand().size();
    GameAction draw;
    draw.type = ActionType::DRAW_CARD;
    draw.playerId = cur->getId();
    ASSERT_TRUE(engine.processAction(draw).success);
    EXPECT_EQ(cur->getHand().size(), before + 2);
    EXPECT_EQ(st->getActivePickCount(), 0);
}

// Regression (audit #3): Hold On keeps the turn; the next plain card passes it on.
TEST(TestGameEngine, HoldOn_SamePlayerGoesAgain) {
    auto state = makeGameStateWithPlayers(3);
    GameEngine engine(std::move(state));
    engine.startNewRound();
    GameState* st = engine.getState();
    core::Player* cur = st->getCurrentPlayer();
    st->setCallCard(std::make_unique<core::Card>(core::Suit::CIRCLE, core::CardValue::THREE));
    size_t one = give(cur, core::Suit::CIRCLE, core::CardValue::ONE);
    ASSERT_TRUE(engine.processAction(play(cur, one)).success);
    EXPECT_EQ(st->getCurrentPlayer(), cur);
    size_t seven = give(cur, core::Suit::CIRCLE, core::CardValue::SEVEN);
    ASSERT_TRUE(engine.processAction(play(cur, seven)).success);
    core::Player* next = st->getCurrentPlayer();
    ASSERT_NE(next, cur);
    size_t nextSeven = give(next, core::Suit::CIRCLE, core::CardValue::SEVEN);
    ASSERT_TRUE(engine.processAction(play(next, nextSeven)).success);
    EXPECT_NE(st->getCurrentPlayer(), next);
}

} // namespace whot::game
