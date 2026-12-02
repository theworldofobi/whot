#include <gtest/gtest.h>
#include "Application.hpp"
#include "TestHelpers.hpp"
#include "Network/MessageProtocol.hpp"
#include "Game/GameState.hpp"
#include <nlohmann/json.hpp>

namespace whot {

using namespace whot::test;

TEST(TestGameplayFlows, Flow_CreateJoinByCodeStart_StateCorrect) {
    ApplicationConfig config;
    config.dbConfig = makeInMemoryDbConfig();
    config.httpPort = 0;
    config.websocketPort = 0;
    Application app(config);
    app.initialize();
    std::string gameId = app.createGame(game::GameConfig{});
    app.joinGame(gameId, "creator", "Alice");
    std::string code = app.getGameCode(gameId);
    app.joinGame(app.getGameIdByCode(code), "player2", "Bob");
    std::string s1 = app.getWebSocketServer()->getSessionManager()->createSession("1");
    app.getWebSocketServer()->getSessionManager()->setGameId(s1, gameId);
    app.getWebSocketServer()->getSessionManager()->setPlayerId(s1, "creator");
    std::string s2 = app.getWebSocketServer()->getSessionManager()->createSession("2");
    app.getWebSocketServer()->getSessionManager()->setGameId(s2, gameId);
    app.getWebSocketServer()->getSessionManager()->setPlayerId(s2, "player2");
    network::Message startMsg;
    startMsg.type = network::MessageType::START_GAME;
    startMsg.gameId = gameId;
    startMsg.playerId = "creator";
    startMsg.payload = "{}";
    app.handleClientMessage(s1, startMsg);
    const game::GameEngine* eng = app.getGame(gameId);
    ASSERT_NE(eng, nullptr);
    EXPECT_EQ(eng->getState()->getPhase(), game::GamePhase::IN_PROGRESS);
    EXPECT_EQ(eng->getState()->getCurrentPlayerIndex(), 0);
    EXPECT_EQ(eng->getState()->getPlayerCount(), 2u);
    EXPECT_NE(eng->getState()->getCallCard(), nullptr);
}

TEST(TestGameplayFlows, Visibility_OtherPlayersHandsHiddenInJson) {
    ApplicationConfig config;
    config.dbConfig = makeInMemoryDbConfig();
    config.httpPort = 0;
    config.websocketPort = 0;
    Application app(config);
    app.initialize();
    game::GameConfig cfg;
    cfg.minPlayers = 2;
    std::string gameId = app.createGame(cfg);
    app.joinGame(gameId, "alice", "Alice");
    app.joinGame(gameId, "bob", "Bob");
    std::string sid = app.getWebSocketServer()->getSessionManager()->createSession("1");
    app.getWebSocketServer()->getSessionManager()->setGameId(sid, gameId);
    app.getWebSocketServer()->getSessionManager()->setPlayerId(sid, "alice");
    network::Message startMsg;
    startMsg.type = network::MessageType::START_GAME;
    startMsg.gameId = gameId;
    startMsg.playerId = "alice";
    startMsg.payload = "{}";
    app.handleClientMessage(sid, startMsg);
    const game::GameEngine* eng = app.getGame(gameId);
    std::string jsonForBob = eng->getState()->toJsonForPlayer("bob");
    EXPECT_TRUE(jsonForBob.find("\"count\"") != std::string::npos);
}

TEST(TestGameplayFlows, TurnOrder_CreatorFirstThenClockwise) {
    ApplicationConfig config;
    config.dbConfig = makeInMemoryDbConfig();
    config.httpPort = 0;
    config.websocketPort = 0;
    Application app(config);
    app.initialize();
    game::GameConfig cfg;
    cfg.minPlayers = 2;
    std::string gameId = app.createGame(cfg);
    app.joinGame(gameId, "p0", "P0");
    app.joinGame(gameId, "p1", "P1");
    std::string sid = app.getWebSocketServer()->getSessionManager()->createSession("1");
    app.getWebSocketServer()->getSessionManager()->setGameId(sid, gameId);
    app.getWebSocketServer()->getSessionManager()->setPlayerId(sid, "p0");
    network::Message startMsg;
    startMsg.type = network::MessageType::START_GAME;
    startMsg.gameId = gameId;
    startMsg.playerId = "p0";
    startMsg.payload = "{}";
    app.handleClientMessage(sid, startMsg);
    const game::GameEngine* eng = app.getGame(gameId);
    ASSERT_NE(eng, nullptr);
    EXPECT_EQ(eng->getState()->getCurrentPlayerIndex(), 0);
    const auto* cur = eng->getState()->getCurrentPlayer();
    ASSERT_NE(cur, nullptr);
    EXPECT_EQ(cur->getId(), "p0");
}

namespace {
struct StartedGame {
    std::unique_ptr<Application> app;
    std::string gameId, aliceSid, bobSid;
};
StartedGame startTwoPlayerGame() {
    ApplicationConfig config;
    config.dbConfig = makeInMemoryDbConfig();
    config.httpPort = 0;
    config.websocketPort = 0;
    StartedGame g;
    g.app = std::make_unique<Application>(config);
    g.app->initialize();
    game::GameConfig cfg;
    cfg.minPlayers = 2;
    g.gameId = g.app->createGame(cfg);
    g.app->joinGame(g.gameId, "alice", "Alice");
    g.app->joinGame(g.gameId, "bob", "Bob");
    auto* mgr = g.app->getWebSocketServer()->getSessionManager();
    g.aliceSid = mgr->createSession("1");
    mgr->setGameId(g.aliceSid, g.gameId);
    mgr->setPlayerId(g.aliceSid, "alice");
    g.bobSid = mgr->createSession("2");
    mgr->setGameId(g.bobSid, g.gameId);
    mgr->setPlayerId(g.bobSid, "bob");
    network::Message start;
    start.type = network::MessageType::START_GAME;
    start.payload = "{}";
    g.app->handleClientMessage(g.aliceSid, start);
    return g;
}
} // namespace

// Audit #4: a dropped connection during a game must not remove the player's seat.
TEST(TestGameplayFlows, Disconnect_InProgress_KeepsSeat) {
    auto g = startTwoPlayerGame();
    const game::GameState* st = g.app->getGame(g.gameId)->getState();
    ASSERT_EQ(st->getPhase(), game::GamePhase::IN_PROGRESS);
    g.app->getWebSocketServer()->handleDisconnection(g.bobSid);
    EXPECT_NE(st->getPlayer("bob"), nullptr);
    EXPECT_EQ(st->getPlayerCount(), 2u);
}

// Audit #5: the playerId in a message is ignored; only the session's player may act.
TEST(TestGameplayFlows, Action_UsesSessionPlayer_NotMessagePlayer) {
    auto g = startTwoPlayerGame();
    game::GameState* st = g.app->getGame(g.gameId)->getState();
    ASSERT_EQ(st->getCurrentPlayer()->getId(), "alice");
    size_t aliceCards = st->getPlayer("alice")->getHand().size();
    network::Message draw;
    draw.type = network::MessageType::DRAW_CARD;
    draw.playerId = "alice";  // forged: bob's session claims to be alice
    draw.payload = "{}";
    g.app->handleClientMessage(g.bobSid, draw);
    EXPECT_EQ(st->getPlayer("alice")->getHand().size(), aliceCards);
    EXPECT_EQ(st->getCurrentPlayer()->getId(), "alice");
}

// Audit #5: a player's view hides other players' hands and real ids (ids are reconnect credentials).
TEST(TestGameplayFlows, PlayerView_HidesOtherIdsAndHands) {
    auto g = startTwoPlayerGame();
    auto j = nlohmann::json::parse(g.app->getGame(g.gameId)->getState()->toJsonForPlayer("alice"));
    std::string dump = j.dump();
    EXPECT_EQ(dump.find("\"bob\""), std::string::npos);
    EXPECT_EQ(j["players"][0]["id"], "alice");
    EXPECT_EQ(j["players"][1]["id"], "seat-1");
    EXPECT_TRUE(j["players"][1]["hand"].contains("count"));
    EXPECT_FALSE(j["players"][1]["hand"].contains("cards"));
}

} // namespace whot
