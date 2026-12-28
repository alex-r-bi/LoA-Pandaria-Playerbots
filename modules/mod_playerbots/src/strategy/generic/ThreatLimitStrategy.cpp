#include "ThreatLimitStrategy.h"

#include "GenericSpellActions.h"
#include "PlayerbotSpec.h"
#include "Playerbots.h"
#include "ThreatManager.h"

#include <set>
#include <string>

namespace
{
    // Percent of the main tank's threat, for "co +threat limit" while AiPlayerbot.OffTankThreatLimit is 0.
    constexpr uint32 DEFAULT_THREAT_LIMIT = 70;
}

bool ThreatLimitStrategy::ShouldHoldThreat(PlayerbotAI* botAI, Unit* target)
{
    if (!target || target->IsPlayer() || !botAI->HasStrategy("threat limit", BOT_STATE_COMBAT))
        return false;

    Player* bot = botAI->GetBot();
    if (!bot->GetGroup() || !PlayerBotSpec::IsTank(bot))
        return false;

    // The main tank has to hold the target: a mob on the bot itself, or loose on somebody else, needs its threat.
    Unit* victim = target->GetVictim();
    Player* mainTank = victim ? victim->ToPlayer() : nullptr;
    if (!mainTank || mainTank == bot || mainTank->GetGroup() != bot->GetGroup() || !PlayerBotSpec::IsMainTank(mainTank))
        return false;

    // ... and to be working on it. A second mob that only follows the main tank is the off tank's to pick up.
    if (mainTank->GetVictim() != target && mainTank->GetTarget() != target->GetGUID())
        return false;

    uint32 const limit = sPlayerbotAIConfig->offTankThreatLimit ? sPlayerbotAIConfig->offTankThreatLimit
                                                                : DEFAULT_THREAT_LIMIT;
    ThreatManager& threatManager = target->GetThreatManager();
    return threatManager.GetThreat(bot) * 100.0f >= threatManager.GetThreat(mainTank) * limit;
}

float ThreatLimitMultiplier::GetValue(Action* action)
{
    if (!action || action->getThreatType() == Action::ActionThreatType::None)
        return 1.0f;

    if (CastSpellAction* spellAction = dynamic_cast<CastSpellAction*>(action))
    {
        static std::set<std::string> const taunts = { "taunt", "reckoning", "growl", "dark command", "provoke" };
        if (taunts.find(spellAction->getSpell()) != taunts.end())
            return 1.0f;
    }

    return ThreatLimitStrategy::ShouldHoldThreat(botAI, AI_VALUE(Unit*, "current target")) ? 0.0f : 1.0f;
}

void ThreatLimitStrategy::InitTriggers(std::vector<TriggerNode*>& triggers)
{
    triggers.push_back(new TriggerNode("off tank threat limit",
        NextAction::array(0, new NextAction("off tank stop attack", ACTION_RAID), nullptr)));
}

void ThreatLimitStrategy::InitMultipliers(std::vector<Multiplier*>& multipliers)
{
    multipliers.push_back(new ThreatLimitMultiplier(botAI));
}
