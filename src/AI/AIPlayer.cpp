#include "../../include/AI/AIPlayer.hpp"
#include "../../include/Game/ActionTypes.hpp"
#include "../../include/Game/RuleEngine.hpp"
#include "../../include/Utils/Random.hpp"

namespace whot::ai {

AIPlayer::AIPlayer(const std::string& id, const std::string& name, DifficultyLevel difficulty)
    : id_(id)
    , name_(name)
    , difficulty_(difficulty)
    , strategy_(DifficultyConfig::createStrategy(difficulty))
{}

game::GameAction AIPlayer::decideAction(const game::GameState& state) {
    game::GameAction action;
    action.playerId = id_;
    action.type = game::ActionType::DRAW_CARD;

    std::vector<size_t> playable = getPlayableCards(state);
    if (!playable.empty()) {
        action.type = game::ActionType::PLAY_CARD;
        action.cardIndex = selectBestCard(state, playable);
        if (DifficultyConfig::shouldMakeMistakes(difficulty_) &&
            whot::utils::Random::getInstance().nextBool(DifficultyConfig::getMistakeProbability(difficulty_))) {
            size_t i = whot::utils::Random::getInstance().nextInt(0, static_cast<int>(playable.size()) - 1);
            action.cardIndex = playable[i];
        }
        const core::Player* cur = state.getCurrentPlayer();
        if (cur && action.cardIndex.has_value() && action.cardIndex.value() < cur->getHand().size()) {
            const core::Card& c = cur->getHand().getCard(action.cardIndex.value());
            if (c.isWhotCard())
                action.chosenSuit = chooseSuitForWhotCard(state);
        }
    }
    return action;
}

core::Suit AIPlayer::chooseSuitForWhotCard(const game::GameState& state) {
    return strategy_->selectSuit(state);
}

void AIPlayer::setDifficulty(DifficultyLevel level) {
    difficulty_ = level;
    strategy_ = DifficultyConfig::createStrategy(level);
}

DifficultyLevel AIPlayer::getDifficulty() const { return difficulty_; }

void AIPlayer::setStrategy(std::unique_ptr<Strategy> strategy) {
    strategy_ = std::move(strategy);
}

std::vector<size_t> AIPlayer::getPlayableCards(const game::GameState& state) const {
    const core::Card* call = state.getCallCard();
    const core::Player* cur = state.getCurrentPlayer();
    if (!call || !cur || cur->getId() != id_) return {};
    // Ask the engine's own rules so bots honour demanded suits and pending picks.
    game::RuleEngine rules;
    std::vector<size_t> out;
    for (size_t i = 0; i < cur->getHand().size(); ++i)
        if (rules.canPlayCard(state, *cur, cur->getHand().getCard(i)))
            out.push_back(i);
    return out;
}

size_t AIPlayer::selectBestCard(const game::GameState& state,
                                const std::vector<size_t>& playableIndices) {
    if (playableIndices.empty()) return 0;
    if (!strategy_) return playableIndices[0];
    return strategy_->selectCard(state, playableIndices);
}

} // namespace whot::ai
