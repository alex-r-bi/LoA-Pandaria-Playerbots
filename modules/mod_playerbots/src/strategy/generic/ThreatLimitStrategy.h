#ifndef _PLAYERBOT_THREATLIMITSTRATEGY_H
#define _PLAYERBOT_THREATLIMITSTRATEGY_H

#include "Multiplier.h"
#include "Strategy.h"

class PlayerbotAI;
class Unit;

// Holds every action that causes threat while ThreatLimitStrategy::ShouldHoldThreat() is true. Taunts pass, so that
// tank swaps keep working.
class ThreatLimitMultiplier : public Multiplier
{
public:
    ThreatLimitMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "threat limit") {}

    float GetValue(Action* action) override;
};

// Beyond AC: keeps an off tank bot from pulling a mob off the main tank. Toggled with "co +threat limit" and
// "co -threat limit"; tank bots only have it by default when AiPlayerbot.OffTankThreatLimit is set.
class ThreatLimitStrategy : public Strategy
{
public:
    ThreatLimitStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}

    std::string const getName() override { return "threat limit"; }
    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    void InitMultipliers(std::vector<Multiplier*>& multipliers) override;

    // True for an off tank bot with this strategy when the main tank holds and attacks this target, and the bot's
    // threat on it has reached the limit.
    static bool ShouldHoldThreat(PlayerbotAI* botAI, Unit* target);
};

#endif
