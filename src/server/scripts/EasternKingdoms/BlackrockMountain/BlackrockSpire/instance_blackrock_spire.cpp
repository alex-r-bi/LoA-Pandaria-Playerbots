/*
* This file is part of the Legends of Azeroth Pandaria Project. See THANKS file for Copyright information
*
* This program is free software; you can redistribute it and/or modify it
* under the terms of the GNU General Public License as published by the
* Free Software Foundation; either version 2 of the License, or (at your
* option) any later version.
*
* This program is distributed in the hope that it will be useful, but WITHOUT
* ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
* FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
* more details.
*
* You should have received a copy of the GNU General Public License along
* with this program. If not, see <http://www.gnu.org/licenses/>.
*/

#include "ObjectMgr.h"
#include "ScriptMgr.h"
#include "ObjectDefines.h"
#include "Cell.h"
#include "CellImpl.h"
#include "GridNotifiers.h"
#include "GridNotifiersImpl.h"
#include "InstanceScript.h"
#include "ScriptedCreature.h"
#include "Player.h"
#include "blackrock_spire.h"

//uint32 const DragonspireRunes[7] = { GO_HALL_RUNE_1, GO_HALL_RUNE_2, GO_HALL_RUNE_3, GO_HALL_RUNE_4, GO_HALL_RUNE_5, GO_HALL_RUNE_6, GO_HALL_RUNE_7 };

uint32 const DragonspireMobs[3] = { NPC_BLACKHAND_DREADWEAVER, NPC_BLACKHAND_SUMMONER, NPC_BLACKHAND_VETERAN };

enum EventIds
{
    EVENT_DARGONSPIRE_ROOM_STORE           = 1,
    EVENT_DARGONSPIRE_ROOM_CHECK           = 2,
    EVENT_UROK_DOOMHOWL_SPAWNS_1           = 3,
    EVENT_UROK_DOOMHOWL_SPAWNS_2           = 4,
    EVENT_UROK_DOOMHOWL_SPAWNS_3           = 5,
    EVENT_UROK_DOOMHOWL_SPAWNS_4           = 6,
    EVENT_UROK_DOOMHOWL_SPAWNS_5           = 7,
    EVENT_UROK_DOOMHOWL_SPAWN_IN           = 8,
    EVENT_UROK_DOOMHOWL_WAVE               = 9,
    EVENT_UROK_DOOMHOWL_FAIL_CHECK         = 10
};

// Urok Doomhowl (quest 4867 "Urok Doomhowl"). Omokk's Head used on Urok's Tribute Pile casts Spawn Challenge to Urok
// (16447), which sends event 4845 here. Port of AC's GO SmartAI on 175621/175584 and its action list 17558400: the
// Challenge to Urok pike and six Ogre Coup Summoning Circles go up, six waves of Urok Enforcers/Ogre Magi come out of
// the circles over 80 seconds, then Urok himself. Same positions and timings as AC.
enum UrokEvent
{
    GO_UROK_PILE                = 175621,
    GO_UROK_CHALLENGE           = 175584,
    GO_UROK_CIRCLE              = 175571,
    NPC_UROK_ENFORCER           = 10601,
    NPC_UROK_MAGUS              = 10602,
    SPELL_SIMPLE_TELEPORT       = 12980,
    SPELL_UROK_SPAWN            = 16473,
    SAY_UROK_SUMMON             = 0
};

Position const UrokCirclePos[6] =
{
    { -14.36f, -389.37f, 48.78f, 0.0f },
    { -27.43f, -372.86f, 49.36f, 0.0f },
    { -19.78f, -372.75f, 49.25f, 0.0f },
    { -31.67f, -385.91f, 48.65f, 0.0f },
    { -37.13f, -369.65f, 50.63f, 0.0f },
    { -46.26f, -376.98f, 50.51f, 0.0f }
};

Position const UrokDoomhowlPos = { -28.57f, -395.78f, 48.78f, 1.41f };

struct UrokWaveSpawn { uint32 delayMs; uint32 entry; uint8 circle; };

// delayMs is the wait after the previous wave (AC action list event_param1); 0 = same wave as the previous line.
UrokWaveSpawn const UrokWaves[] =
{
    {  2000, NPC_UROK_ENFORCER, 2 }, {     0, NPC_UROK_ENFORCER, 3 }, { 0, NPC_UROK_MAGUS, 4 },
    { 15000, NPC_UROK_ENFORCER, 0 }, {     0, NPC_UROK_MAGUS,    1 },
    { 10000, NPC_UROK_MAGUS,    3 },
    { 15000, NPC_UROK_ENFORCER, 5 }, {     0, NPC_UROK_MAGUS,    4 },
    { 10000, NPC_UROK_ENFORCER, 1 },
    { 15000, NPC_UROK_MAGUS,    5 }, {     0, NPC_UROK_ENFORCER, 0 }
};

uint32 const UrokDoomhowlDelayMs = 15000; // after the last wave

class instance_blackrock_spire : public InstanceMapScript
{
public:
    instance_blackrock_spire() : InstanceMapScript(BRSScriptName, 229) { }

    struct instance_blackrock_spireMapScript : public InstanceScript
    {
        instance_blackrock_spireMapScript(InstanceMap* map) : InstanceScript(map)
        {
            SetBossNumber(EncounterCount);
            HighlordOmokk             = ObjectGuid::Empty;
            ShadowHunterVoshgajin     = ObjectGuid::Empty;
            WarMasterVoone            = ObjectGuid::Empty;
            MotherSmolderweb          = ObjectGuid::Empty;
            UrokDoomhowl              = ObjectGuid::Empty;
            QuartermasterZigris       = ObjectGuid::Empty;
            GizrultheSlavener         = ObjectGuid::Empty;
            Halycon                   = ObjectGuid::Empty;
            OverlordWyrmthalak        = ObjectGuid::Empty;
            PyroguardEmberseer        = ObjectGuid::Empty;
            WarchiefRendBlackhand     = ObjectGuid::Empty;
            Gyth                      = ObjectGuid::Empty;
            LordVictorNefarius        = ObjectGuid::Empty;
            TheBeast                  = ObjectGuid::Empty;
            GeneralDrakkisath         = ObjectGuid::Empty;
            go_emberseerin            = ObjectGuid::Empty;
            go_doors                  = ObjectGuid::Empty;
            go_emberseerout           = ObjectGuid::Empty;
            go_blackrockaltar         = ObjectGuid::Empty;
            go_portcullis_active      = ObjectGuid::Empty;
            go_portcullis_tobossrooms = ObjectGuid::Empty;
        }

        void OnCreatureCreate(Creature* creature) override
        {
            switch (creature->GetEntry())
            {
                case NPC_HIGHLORD_OMOKK:
                    HighlordOmokk = creature->GetGUID();
                    break;
                case NPC_SHADOW_HUNTER_VOSHGAJIN:
                    ShadowHunterVoshgajin = creature->GetGUID();
                    break;
                case NPC_WARMASTER_VOONE:
                    WarMasterVoone = creature->GetGUID();
                    break;
                case NPC_MOTHER_SMOLDERWEB:
                    MotherSmolderweb = creature->GetGUID();
                    break;
                case NPC_UROK_DOOMHOWL:
                    UrokDoomhowl = creature->GetGUID();
                    break;
                case NPC_QUARTERMASTER_ZIGRIS:
                    QuartermasterZigris = creature->GetGUID();
                    break;
                case NPC_GIZRUL_THE_SLAVENER:
                    GizrultheSlavener = creature->GetGUID();
                    break;
                case NPC_HALYCON:
                    Halycon = creature->GetGUID();
                    break;
                case NPC_OVERLORD_WYRMTHALAK:
                    OverlordWyrmthalak = creature->GetGUID();
                    break;
                case NPC_PYROGAURD_EMBERSEER:
                    PyroguardEmberseer = creature->GetGUID();
                    if (GetBossState(DATA_PYROGAURD_EMBERSEER) == DONE)
                        creature->DisappearAndDie();
                    break;
                case NPC_WARCHIEF_REND_BLACKHAND:
                    WarchiefRendBlackhand = creature->GetGUID();
                    if (GetBossState(DATA_GYTH) == DONE)
                        creature->DisappearAndDie();
                    break;
                case NPC_GYTH:
                    Gyth = creature->GetGUID();
                    break;
                case NPC_THE_BEAST:
                    TheBeast = creature->GetGUID();
                    break;
                case NPC_GENERAL_DRAKKISATH:
                    GeneralDrakkisath = creature->GetGUID();
                    break;
                case NPC_LORD_VICTOR_NEFARIUS:
                    LordVictorNefarius = creature->GetGUID();
                    if (GetBossState(DATA_GYTH) == DONE)
                        creature->DisappearAndDie();
                    break;
             }
         }

        void OnUnitDeath(Unit* unit) override
        {
            if (unit->GetEntry() == 10161)
                DoStartCriteria(CRITERIA_START_TYPE_CREATURE, 10161);
        }

        void OnGameObjectCreate(GameObject* go) override
        {
            switch (go->GetEntry())
            {
                case GO_WHELP_SPAWNER:
                    go->CastSpell(NULL, SPELL_SUMMON_ROOKERY_WHELP);
                    break;
                case GO_EMBERSEER_IN:
                    go_emberseerin = go->GetGUID();
                    if (GetBossState(DATA_DRAGONSPIRE_ROOM) == DONE)
                        HandleGameObject(ObjectGuid::Empty, true, go);
                    break;
                case GO_DOORS:
                    go_doors = go->GetGUID();
                    if (GetBossState(DATA_DRAGONSPIRE_ROOM) == DONE)
                        HandleGameObject(ObjectGuid::Empty, true, go);
                    break;
                case GO_EMBERSEER_OUT:
                    go_emberseerout = go->GetGUID();
                    if (GetBossState(DATA_PYROGAURD_EMBERSEER) == DONE)
                        HandleGameObject(ObjectGuid::Empty, true, go);
                    break;
                case GO_HALL_RUNE_1:
                    go_roomrunes[0] = go->GetGUID();
                    if (GetBossState(DATA_HALL_RUNE_1) == DONE)
                        HandleGameObject(ObjectGuid::Empty, false, go);
                    break;
                case GO_HALL_RUNE_2:
                    go_roomrunes[1] = go->GetGUID();
                    if (GetBossState(DATA_HALL_RUNE_2) == DONE)
                        HandleGameObject(ObjectGuid::Empty, false, go);
                    break;
                case GO_HALL_RUNE_3:
                    go_roomrunes[2] = go->GetGUID();
                    if (GetBossState(DATA_HALL_RUNE_3) == DONE)
                        HandleGameObject(ObjectGuid::Empty, false, go);
                    break;
                case GO_HALL_RUNE_4:
                    go_roomrunes[3] = go->GetGUID();
                    if (GetBossState(DATA_HALL_RUNE_4) == DONE)
                        HandleGameObject(ObjectGuid::Empty, false, go);
                    break;
                case GO_HALL_RUNE_5:
                    go_roomrunes[4] = go->GetGUID();
                    if (GetBossState(DATA_HALL_RUNE_5) == DONE)
                        HandleGameObject(ObjectGuid::Empty, false, go);
                    break;
                case GO_HALL_RUNE_6:
                    go_roomrunes[5] = go->GetGUID();
                    if (GetBossState(DATA_HALL_RUNE_6) == DONE)
                        HandleGameObject(ObjectGuid::Empty, false, go);
                    break;
                case GO_HALL_RUNE_7:
                    go_roomrunes[6] = go->GetGUID();
                    if (GetBossState(DATA_HALL_RUNE_7) == DONE)
                        HandleGameObject(ObjectGuid::Empty, false, go);
                    break;
                case GO_EMBERSEER_RUNE_1:
                    go_emberseerrunes[0] = go->GetGUID();
                    if (GetBossState(DATA_PYROGAURD_EMBERSEER) == DONE)
                        HandleGameObject(ObjectGuid::Empty, false, go);
                    break;
                case GO_EMBERSEER_RUNE_2:
                    go_emberseerrunes[1] = go->GetGUID();
                    if (GetBossState(DATA_PYROGAURD_EMBERSEER) == DONE)
                        HandleGameObject(ObjectGuid::Empty, false, go);
                    break;
                case GO_EMBERSEER_RUNE_3:
                    go_emberseerrunes[2] = go->GetGUID();
                    if (GetBossState(DATA_PYROGAURD_EMBERSEER) == DONE)
                        HandleGameObject(ObjectGuid::Empty, false, go);
                    break;
                case GO_EMBERSEER_RUNE_4:
                    go_emberseerrunes[3] = go->GetGUID();
                    if (GetBossState(DATA_PYROGAURD_EMBERSEER) == DONE)
                        HandleGameObject(ObjectGuid::Empty, false, go);
                    break;
                case GO_EMBERSEER_RUNE_5:
                    go_emberseerrunes[4] = go->GetGUID();
                    if (GetBossState(DATA_PYROGAURD_EMBERSEER) == DONE)
                        HandleGameObject(ObjectGuid::Empty, false, go);
                    break;
                case GO_EMBERSEER_RUNE_6:
                    go_emberseerrunes[5] = go->GetGUID();
                    if (GetBossState(DATA_PYROGAURD_EMBERSEER) == DONE)
                        HandleGameObject(ObjectGuid::Empty, false, go);
                    break;
                case GO_EMBERSEER_RUNE_7:
                    go_emberseerrunes[6] = go->GetGUID();
                    if (GetBossState(DATA_PYROGAURD_EMBERSEER) == DONE)
                        HandleGameObject(ObjectGuid::Empty, false, go);
                    break;
                case GO_PORTCULLIS_ACTIVE:
                    go_portcullis_active = go->GetGUID();
                    if (GetBossState(DATA_GYTH) == DONE)
                        HandleGameObject(ObjectGuid::Empty, true, go);
                    break;
                case GO_PORTCULLIS_TOBOSSROOMS:
                    go_portcullis_tobossrooms = go->GetGUID();
                    if (GetBossState(DATA_GYTH) == DONE)
                        HandleGameObject(ObjectGuid::Empty, true, go);
                    break;
                case GO_UROK_PILE:
                    go_urokPile = go->GetGUID();
                    // Urok already killed in this instance: no second challenge.
                    if (GetBossState(DATA_UROK_DOOMHOWL) == DONE)
                        go->SetLootState(GO_JUST_DEACTIVATED);
                    break;
                default:
                    break;
            }
        }

        bool SetBossState(uint32 type, EncounterState state) override
        {
            if (!InstanceScript::SetBossState(type, state))
                return false;

            switch (type)
            {
                case DATA_HIGHLORD_OMOKK:
                case DATA_SHADOW_HUNTER_VOSHGAJIN:
                case DATA_WARMASTER_VOONE:
                case DATA_MOTHER_SMOLDERWEB:
                case DATA_UROK_DOOMHOWL:
                case DATA_QUARTERMASTER_ZIGRIS:
                case DATA_GIZRUL_THE_SLAVENER:
                case DATA_HALYCON:
                case DATA_OVERLORD_WYRMTHALAK:
                case DATA_PYROGAURD_EMBERSEER:
                case DATA_WARCHIEF_REND_BLACKHAND:
                case DATA_GYTH:
                case DATA_THE_BEAST:
                case DATA_GENERAL_DRAKKISATH:
                case DATA_DRAGONSPIRE_ROOM:
                    break;
                default:
                    break;
            }

             return true;
        }

        void ProcessEvent(WorldObject* /*gameObject*/, uint32 eventId) override
        {
            switch (eventId)
            {
                case EVENT_PYROGUARD_EMBERSEER:
                    if (GetBossState(DATA_PYROGAURD_EMBERSEER) == NOT_STARTED)
                    {
                        if (Creature* Emberseer = instance->GetCreature(PyroguardEmberseer))
                            Emberseer->AI()->SetData(1, 1);
                    }
                    break;
                case EVENT_UROK_DOOMHOWL:
                    // Was an empty block checking GetBossState(NPC_UROK_DOOMHOWL) (the creature entry, not the
                    // encounter id), so Urok never came and quest 4867 couldn't be completed.
                    if (GetBossState(DATA_UROK_DOOMHOWL) == NOT_STARTED && UrokWaveIndex < 0)
                        StartUrokEvent();
                    break;
                default:
                    break;
            }
        }

        void SetData(uint32 type, uint32 data) override
        {
            switch (type)
            {
                case AREATRIGGER:
                    if (data == AREATRIGGER_DRAGONSPIRE_HALL)
                    {
                        if (GetBossState(DATA_DRAGONSPIRE_ROOM) != DONE)
                            Events.ScheduleEvent(EVENT_DARGONSPIRE_ROOM_STORE, 1000);
                    }
                default:
                    break;
            }
        }

        ObjectGuid GetGuidData(uint32 type) const override
        {
            switch (type)
            {
                case DATA_HIGHLORD_OMOKK:
                    return HighlordOmokk;
                    break;
                case DATA_SHADOW_HUNTER_VOSHGAJIN:
                    return ShadowHunterVoshgajin;
                    break;
                case DATA_WARMASTER_VOONE:
                    return WarMasterVoone;
                    break;
                case DATA_MOTHER_SMOLDERWEB:
                    return MotherSmolderweb;
                    break;
                case DATA_UROK_DOOMHOWL:
                    return UrokDoomhowl;
                    break;
                case DATA_QUARTERMASTER_ZIGRIS:
                    return QuartermasterZigris;
                    break;
                case DATA_GIZRUL_THE_SLAVENER:
                    return GizrultheSlavener;
                    break;
                case DATA_HALYCON:
                    return Halycon;
                    break;
                case DATA_OVERLORD_WYRMTHALAK:
                    return OverlordWyrmthalak;
                    break;
                case DATA_PYROGAURD_EMBERSEER:
                    return PyroguardEmberseer;
                    break;
                case DATA_WARCHIEF_REND_BLACKHAND:
                    return WarchiefRendBlackhand;
                    break;
                case DATA_GYTH:
                    return Gyth;
                    break;
                case DATA_THE_BEAST:
                    return TheBeast;
                    break;
                case DATA_GENERAL_DRAKKISATH:
                    return GeneralDrakkisath;
                    break;
                case GO_EMBERSEER_IN:
                    return go_emberseerin;
                    break;
                case GO_DOORS:
                    return go_doors;
                    break;
                case GO_EMBERSEER_OUT:
                    return go_emberseerout;
                    break;
                case GO_HALL_RUNE_1:
                    return go_roomrunes[0];
                    break;
                case GO_HALL_RUNE_2:
                    return go_roomrunes[1];
                    break;
                case GO_HALL_RUNE_3:
                    return go_roomrunes[2];
                    break;
                case GO_HALL_RUNE_4:
                    return go_roomrunes[3];
                    break;
                case GO_HALL_RUNE_5:
                    return go_roomrunes[4];
                    break;
                case GO_HALL_RUNE_6:
                    return go_roomrunes[5];
                    break;
                case GO_HALL_RUNE_7:
                    return go_roomrunes[6];
                    break;
                case GO_EMBERSEER_RUNE_1:
                    return go_emberseerrunes[0];
                    break;
                case GO_EMBERSEER_RUNE_2:
                    return go_emberseerrunes[1];
                    break;
                case GO_EMBERSEER_RUNE_3:
                    return go_emberseerrunes[2];
                    break;
                case GO_EMBERSEER_RUNE_4:
                    return go_emberseerrunes[3];
                    break;
                case GO_EMBERSEER_RUNE_5:
                    return go_emberseerrunes[4];
                    break;
                case GO_EMBERSEER_RUNE_6:
                    return go_emberseerrunes[5];
                    break;
                case GO_EMBERSEER_RUNE_7:
                    return go_emberseerrunes[6];
                    break;
                case GO_PORTCULLIS_ACTIVE:
                    return go_portcullis_active;
                    break;
                case GO_PORTCULLIS_TOBOSSROOMS:
                    return go_portcullis_tobossrooms;
                    break;
            }
            return ObjectGuid::Empty;
        }

        void Update(uint32 diff) override
        {
            Events.Update(diff);

            while (uint32 eventId = Events.ExecuteEvent())
            {
                switch (eventId)
                {
                    case EVENT_DARGONSPIRE_ROOM_STORE:
                        Dragonspireroomstore();
                        Events.ScheduleEvent(EVENT_DARGONSPIRE_ROOM_CHECK, 3000);
                        break;
                    case EVENT_DARGONSPIRE_ROOM_CHECK:
                        Dragonspireroomcheck();
                        if ((GetBossState(DATA_DRAGONSPIRE_ROOM) != DONE))
                            Events.ScheduleEvent(EVENT_DARGONSPIRE_ROOM_CHECK, 3000);
                        break;
                    case EVENT_UROK_DOOMHOWL_WAVE:
                        UrokNextWave();
                        break;
                    case EVENT_UROK_DOOMHOWL_FAIL_CHECK:
                        UrokFailCheck();
                        break;
                    default:
                         break;
                }
            }
        }

        void Dragonspireroomstore()
        {
            uint8 creaturecount;

            for (uint8 i = 0; i < 7; ++i)
            {
                creaturecount = 0;

                if (GameObject* rune = instance->GetGameObject(go_roomrunes[i]))
                {
                    for (uint8 ii = 0; ii < 3; ++ii)
                    {
                        std::list<Creature*> creatureList;
                        GetCreatureListWithEntryInGrid(creatureList, rune, DragonspireMobs[ii], 15.0f);
                        for (std::list<Creature*>::iterator itr = creatureList.begin(); itr != creatureList.end(); ++itr)
                        {
                            if (Creature* creatureList = *itr)
                            {
                                runecreaturelist[i] [creaturecount] = creatureList->GetGUID();
                                ++creaturecount;
                            }
                        }
                    }
                }
            }
        }

        void Dragonspireroomcheck()
        {
            Creature* mob = NULL;
            GameObject* rune = NULL;

            for (uint8 i = 0; i < 7; ++i)
            {
                bool _mobAlive = false;
                rune = instance->GetGameObject(go_roomrunes[i]);
                if (!rune)
                    continue;

                if (rune->GetGoState() == GO_STATE_ACTIVE)
                {
                    for (uint8 ii = 0; ii < 5; ++ii)
                    {
                        mob = instance->GetCreature(runecreaturelist[i][ii]);
                        if (mob && mob->IsAlive())
                            _mobAlive = true;
                    }
                }

                if (!_mobAlive && rune->GetGoState() == GO_STATE_ACTIVE)
                {
                    HandleGameObject(ObjectGuid::Empty, false, rune);

                    switch (rune->GetEntry())
                    {
                        case GO_HALL_RUNE_1:
                            SetBossState(DATA_HALL_RUNE_1, DONE);
                            break;
                        case GO_HALL_RUNE_2:
                            SetBossState(DATA_HALL_RUNE_2, DONE);
                            break;
                        case GO_HALL_RUNE_3:
                            SetBossState(DATA_HALL_RUNE_3, DONE);
                            break;
                        case GO_HALL_RUNE_4:
                            SetBossState(DATA_HALL_RUNE_4, DONE);
                            break;
                        case GO_HALL_RUNE_5:
                            SetBossState(DATA_HALL_RUNE_5, DONE);
                            break;
                        case GO_HALL_RUNE_6:
                            SetBossState(DATA_HALL_RUNE_6, DONE);
                            break;
                        case GO_HALL_RUNE_7:
                            SetBossState(DATA_HALL_RUNE_7, DONE);
                            break;
                        default:
                            break;
                    }
                }
            }

            if (GetBossState(DATA_HALL_RUNE_1) == DONE && GetBossState(DATA_HALL_RUNE_2) == DONE && GetBossState(DATA_HALL_RUNE_3) == DONE &&
                GetBossState(DATA_HALL_RUNE_4) == DONE && GetBossState(DATA_HALL_RUNE_5) == DONE && GetBossState(DATA_HALL_RUNE_6) == DONE &&
                GetBossState(DATA_HALL_RUNE_7) == DONE)
            {
                SetBossState(DATA_DRAGONSPIRE_ROOM, DONE);
                if (GameObject* door1 = instance->GetGameObject(go_emberseerin))
                    HandleGameObject(ObjectGuid::Empty, true, door1);
                if (GameObject* door2 = instance->GetGameObject(go_doors))
                    HandleGameObject(ObjectGuid::Empty, true, door2);
            }
        }

        void StartUrokEvent()
        {
            GameObject* pile = instance->GetGameObject(go_urokPile);
            if (!pile)
                return;

            UrokWaveIndex = 0;
            SetBossState(DATA_UROK_DOOMHOWL, IN_PROGRESS);

            if (GameObject* challenge = pile->SummonGameObject(GO_UROK_CHALLENGE, pile->GetPositionX(), pile->GetPositionY(), pile->GetPositionZ(), pile->GetOrientation(), { }, 600))
                go_urokChallenge = challenge->GetGUID();

            for (Position const& pos : UrokCirclePos)
                if (GameObject* circle = pile->SummonGameObject(GO_UROK_CIRCLE, pos.GetPositionX(), pos.GetPositionY(), pos.GetPositionZ(), 0.0f, { }, 600))
                    go_urokCircles.push_back(circle->GetGUID());

            pile->SetLootState(GO_JUST_DEACTIVATED);

            Events.ScheduleEvent(EVENT_UROK_DOOMHOWL_WAVE, UrokWaves[0].delayMs + 500);
            Events.ScheduleEvent(EVENT_UROK_DOOMHOWL_FAIL_CHECK, 5000);
        }

        WorldObject* UrokSummoner()
        {
            if (GameObject* challenge = instance->GetGameObject(go_urokChallenge))
                return challenge;
            return instance->GetGameObject(go_urokPile);
        }

        void UrokNextWave()
        {
            WorldObject* summoner = UrokSummoner();
            if (!summoner || UrokWaveIndex < 0)
                return;

            uint8 const waveCount = sizeof(UrokWaves) / sizeof(UrokWaves[0]);
            if (UrokWaveIndex >= waveCount)
            {
                // The last wave is out: Urok comes, the challenge and the circles go (AC boss_urok_doomhowl::InitializeAI).
                if (Creature* urok = summoner->SummonCreature(NPC_UROK_DOOMHOWL, UrokDoomhowlPos, TEMPSUMMON_DEAD_DESPAWN))
                {
                    UrokSummons.push_back(urok->GetGUID());
                    urok->CastSpell(urok, SPELL_UROK_SPAWN, true);
                    if (urok->IsAIEnabled)
                    {
                        urok->AI()->Talk(SAY_UROK_SUMMON);
                        urok->AI()->DoZoneInCombat(urok, 100.0f);
                    }
                }
                RemoveUrokObjects();
                UrokWaveIndex = waveCount + 1; // waves done; the fail check keeps running until Urok dies
                return;
            }

            // Everything in this wave: the first line plus the lines after it with no delay.
            do
            {
                UrokWaveSpawn const& spawn = UrokWaves[UrokWaveIndex];
                Position const& circle = UrokCirclePos[spawn.circle];
                if (Creature* ogre = summoner->SummonCreature(spawn.entry, circle, TEMPSUMMON_TIMED_DESPAWN_OUT_OF_COMBAT, 120000ms))
                {
                    UrokSummons.push_back(ogre->GetGUID());
                    ogre->CastSpell(ogre, SPELL_SIMPLE_TELEPORT, true);
                    // AC: they walk up to the Challenge to Urok and wait there for the challengers.
                    float x, y, z;
                    summoner->GetNearPoint(ogre, x, y, z, 3.0f, summoner->GetAngle(ogre));
                    ogre->GetMotionMaster()->MovePoint(1, x, y, z);
                }
                ++UrokWaveIndex;
            } while (UrokWaveIndex < waveCount && UrokWaves[UrokWaveIndex].delayMs == 0);

            Events.ScheduleEvent(EVENT_UROK_DOOMHOWL_WAVE, UrokWaveIndex < waveCount ? UrokWaves[UrokWaveIndex].delayMs : UrokDoomhowlDelayMs);
        }

        void UrokFailCheck()
        {
            if (UrokWaveIndex < 0)
                return;

            if (GetBossState(DATA_UROK_DOOMHOWL) == DONE)
            {
                UrokWaveIndex = -1;
                UrokSummons.clear();
                RemoveUrokObjects();
                return;
            }

            // AC fails the event when the challengers walk away or die. Here: nobody alive within 100 yd of the pile.
            bool challengerNear = false;
            if (GameObject* pile = instance->GetGameObject(go_urokPile))
            {
                Map::PlayerList const& players = instance->GetPlayers();
                for (Map::PlayerList::const_iterator itr = players.begin(); itr != players.end(); ++itr)
                    if (Player* player = itr->GetSource())
                        if (player->IsAlive() && !player->IsGameMaster() && player->IsWithinDist(pile, 100.0f))
                            challengerNear = true;
            }

            if (challengerNear)
            {
                Events.ScheduleEvent(EVENT_UROK_DOOMHOWL_FAIL_CHECK, 5000);
                return;
            }

            // Reset so the group can try again: despawn the ogres (and Urok), put the pile back.
            Events.CancelEvent(EVENT_UROK_DOOMHOWL_WAVE);
            for (ObjectGuid const& guid : UrokSummons)
                if (Creature* summon = instance->GetCreature(guid))
                    summon->DespawnOrUnsummon();
            UrokSummons.clear();
            RemoveUrokObjects();
            if (GameObject* pile = instance->GetGameObject(go_urokPile))
            {
                pile->SetLootState(GO_READY);
                pile->Respawn();
            }
            UrokWaveIndex = -1;
            SetBossState(DATA_UROK_DOOMHOWL, NOT_STARTED);
        }

        void RemoveUrokObjects()
        {
            if (GameObject* challenge = instance->GetGameObject(go_urokChallenge))
                challenge->Delete();
            go_urokChallenge = ObjectGuid::Empty;
            for (ObjectGuid const& guid : go_urokCircles)
                if (GameObject* circle = instance->GetGameObject(guid))
                    circle->Delete();
            go_urokCircles.clear();
        }

        std::string GetSaveData() override
        {
            OUT_SAVE_INST_DATA;

            std::ostringstream saveStream;
            saveStream << "B S " << GetBossSaveData();

            OUT_SAVE_INST_DATA_COMPLETE;
            return saveStream.str();
        }

        void Load(const char* strIn) override
        {
            if (!strIn)
            {
                OUT_LOAD_INST_DATA_FAIL;
                return;
            }

            OUT_LOAD_INST_DATA(strIn);

            char dataHead1, dataHead2;

            std::istringstream loadStream(strIn);
            loadStream >> dataHead1 >> dataHead2;

            if (dataHead1 == 'B' && dataHead2 == 'S')
            {
                for (uint8 i = 0; i < EncounterCount; ++i)
                {
                    uint32 tmpState;
                    loadStream >> tmpState;
                    if (tmpState == IN_PROGRESS || tmpState > SPECIAL)
                        tmpState = NOT_STARTED;

                    SetBossState(i, EncounterState(tmpState));
                }
            }
            else
                OUT_LOAD_INST_DATA_FAIL;

            OUT_LOAD_INST_DATA_COMPLETE;
        }

        protected:
            EventMap Events;
            uint32 encounter[EncounterCount];
            std::string m_strInstData;
            ObjectGuid HighlordOmokk;
            ObjectGuid ShadowHunterVoshgajin;
            ObjectGuid WarMasterVoone;
            ObjectGuid MotherSmolderweb;
            ObjectGuid UrokDoomhowl;
            ObjectGuid QuartermasterZigris;
            ObjectGuid GizrultheSlavener;
            ObjectGuid Halycon;
            ObjectGuid OverlordWyrmthalak;
            ObjectGuid PyroguardEmberseer;
            ObjectGuid WarchiefRendBlackhand;
            ObjectGuid Gyth;
            ObjectGuid LordVictorNefarius;
            ObjectGuid TheBeast;
            ObjectGuid GeneralDrakkisath;
            ObjectGuid go_emberseerin;
            ObjectGuid go_doors;
            ObjectGuid go_emberseerout;
            ObjectGuid go_blackrockaltar;
            ObjectGuid go_roomrunes[7];
            ObjectGuid go_emberseerrunes[7];
            ObjectGuid runecreaturelist[7][5];
            ObjectGuid go_portcullis_active;
            ObjectGuid go_portcullis_tobossrooms;
            ObjectGuid go_urokPile;
            ObjectGuid go_urokChallenge;
            GuidVector go_urokCircles;
            GuidVector UrokSummons;
            int32 UrokWaveIndex = -1; // -1: event not running
    };

    InstanceScript* GetInstanceScript(InstanceMap* map) const override
    {
        return new instance_blackrock_spireMapScript(map);
    }
};

/*#####
# at_dragonspire_hall
#####*/

class at_dragonspire_hall : public AreaTriggerScript
{
public:
    at_dragonspire_hall() : AreaTriggerScript("at_dragonspire_hall") { }

    bool OnTrigger(Player* player, const AreaTriggerEntry* /*at*/) override
    {
        if (player && player->IsAlive())
        {
            if (InstanceScript* instance = player->GetInstanceScript())
            {
                instance->SetData(AREATRIGGER, AREATRIGGER_DRAGONSPIRE_HALL);
                return true;
            }
        }

        return false;
    }
};

/*#####
# at_blackrock_stadium
#####*/

class at_blackrock_stadium : public AreaTriggerScript
{
public:
    at_blackrock_stadium() : AreaTriggerScript("at_blackrock_stadium") { }

    bool OnTrigger(Player* player, const AreaTriggerEntry* /*at*/) override
    {
        if (player && player->IsAlive())
        {
            InstanceScript* instance = player->GetInstanceScript();
            if (!instance)
                return false;

            if (Creature* rend = player->FindNearestCreature(NPC_WARCHIEF_REND_BLACKHAND, 50.0f))
            {
                rend->AI()->SetData(AREATRIGGER, AREATRIGGER_BLACKROCK_STADIUM);
                return true;
            }
        }

        return false;
    }
};

void AddSC_instance_blackrock_spire()
{
    new instance_blackrock_spire();
    new at_dragonspire_hall();
    new at_blackrock_stadium();
}
