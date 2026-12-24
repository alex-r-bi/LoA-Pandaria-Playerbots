#ifndef _PLAYERBOT_TANKASSISTSTRATEGY_H
#define _PLAYERBOT_TANKASSISTSTRATEGY_H

#include "Multiplier.h"
#include "Strategy.h"

class PlayerbotAI;
class Unit;

// Beyond AC (AiPlayerbot.OffTankThreatLimit, off by default): holds every action that causes threat while
// TankAssistStrategy::ShouldHoldThreat() is true. Taunts pass, so that tank swaps keep working.
class OffTankThreatMultiplier : public Multiplier
{
public:
    OffTankThreatMultiplier(PlayerbotAI* botAI) : Multiplier(botAI, "off tank threat") {}

    float GetValue(Action* action) override;
};

class TankAssistStrategy : public Strategy
{
public:
    TankAssistStrategy(PlayerbotAI* botAI) : Strategy(botAI) {}

    std::string const getName() override { return "tank assist"; }
    uint32 GetType() const override { return STRATEGY_TYPE_TANK; }
    void InitTriggers(std::vector<TriggerNode*>& triggers) override;
    void InitMultipliers(std::vector<Multiplier*>& multipliers) override;

    // True for an off tank bot when the main tank holds and attacks this target, and the bot's threat on it has
    // reached AiPlayerbot.OffTankThreatLimit percent of the main tank's.
    static bool ShouldHoldThreat(PlayerbotAI* botAI, Unit* target);
};

#endif
