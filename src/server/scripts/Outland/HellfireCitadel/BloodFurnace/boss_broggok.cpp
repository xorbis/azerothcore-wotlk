/*
 * This file is part of the AzerothCore Project. See AUTHORS file for Copyright information
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program. If not, see <http://www.gnu.org/licenses/>.
 */

#include "CreatureScript.h"
#include "GameObjectScript.h"
#include "ScriptedCreature.h"
#include "SpellAuraEffects.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"
#include "blood_furnace.h"
#include "Player.h"
#include "SpellMgr.h"

enum Say
{
    SAY_AGGRO               = 0
};

enum Spells
{
    SPELL_SLIME_SPRAY       = 30913,
    SPELL_POISON_CLOUD      = 30916,
    SPELL_POISON_BOLT       = 30917,
    SPELL_POISON            = 30914
};

struct boss_broggok : public BossAI
{
    boss_broggok(Creature* creature) : BossAI(creature, DATA_BROGGOK) { }

    void Reset() override
    {
        _Reset();
        me->SetReactState(REACT_PASSIVE);
        me->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
        me->SetImmuneToAll(true);
    }

    void JustEngagedWith(Unit* /*who*/) override
    {
        Talk(SAY_AGGRO);
        _JustEngagedWith();
    }

    void JustSummoned(Creature* summoned) override
    {
        summons.Summon(summoned);
        summoned->SetFaction(FACTION_MONSTER_2);
        summoned->SetUnitFlag(UNIT_FLAG_NON_ATTACKABLE | UNIT_FLAG_NOT_SELECTABLE);
        summoned->CastSpell(summoned, SPELL_POISON, true, 0, 0, me->GetGUID());
    }

    // XorWoW: during the gauntlet Broggok stays out of combat so the group drops combat between
    // waves and can resurrect (instance_blood_furnace.cpp holds the next cell while anyone is
    // dead). He used to keep the wipe check through zone combat, so it is done here instead:
    // nobody alive in the instance resets the gauntlet.
    void UpdateAI(uint32 diff) override
    {
        if (!me->IsEngaged() && instance->GetBossState(DATA_BROGGOK) == IN_PROGRESS)
        {
            _wipeCheckTimer += diff;
            if (_wipeCheckTimer >= 2000)
            {
                _wipeCheckTimer = 0;
                if (!AnyPlayerAlive())
                    Reset();
            }
            return;
        }

        BossAI::UpdateAI(diff);
    }

    bool AnyPlayerAlive() const
    {
        for (MapReference const& ref : me->GetMap()->GetPlayers())
            if (Player* player = ref.GetSource())
                if (!player->IsGameMaster() && player->IsAlive())
                    return true;
        return false;
    }

    void DoAction(int32 action) override
    {
        switch (action)
        {
            case ACTION_PREPARE_BROGGOK:
                _wipeCheckTimer = 0;
                instance->SetBossState(DATA_BROGGOK, IN_PROGRESS);
                break;
            case ACTION_ACTIVATE_BROGGOK:
                me->SetInCombatWithZone();
                scheduler.Schedule(10s, [this](TaskContext context)
                {
                    DoCastVictim(SPELL_SLIME_SPRAY);
                    context.Repeat(7s, 12s);
                }).Schedule(5s, [this](TaskContext context)
                {
                    DoCastRandomTarget(SPELL_POISON_BOLT);
                    context.Repeat(6s, 11s);
                }).Schedule(7s, [this](TaskContext context)
                {
                    DoCastSelf(SPELL_POISON_CLOUD);
                    context.Repeat(20s);
                });
                me->SetReactState(REACT_AGGRESSIVE);
                me->RemoveUnitFlag(UNIT_FLAG_NON_ATTACKABLE);
                me->SetImmuneToAll(false);
                break;
        }
    }

private:
    uint32 _wipeCheckTimer = 0;
};

class go_broggok_lever : public GameObjectScript
{
public:
    go_broggok_lever() : GameObjectScript("go_broggok_lever") {}

    bool OnGossipHello(Player* /*player*/, GameObject* go) override
    {
        if (InstanceScript* instance = go->GetInstanceScript())
            if (instance->GetBossState(DATA_BROGGOK) == NOT_STARTED)
                if (Creature* broggok = instance->GetCreature(DATA_BROGGOK))
                    broggok->AI()->DoAction(ACTION_PREPARE_BROGGOK);

        go->UseDoorOrButton();
        return false;
    }
};

// 30914, 38462 - Poison (Broggok)
class spell_broggok_poison_cloud : public AuraScript
{
    PrepareAuraScript(spell_broggok_poison_cloud);

    bool Validate(SpellInfo const* spellInfo) override
    {
        if (!sSpellMgr->GetSpellInfo(spellInfo->Effects[EFFECT_0].TriggerSpell))
            return false;

        return true;
    }

    void PeriodicTick(AuraEffect const* aurEff)
    {
        PreventDefaultAction();

        uint32 triggerSpell = GetSpellInfo()->Effects[aurEff->GetEffIndex()].TriggerSpell;
        int32 mod = int32(((float(aurEff->GetTickNumber()) / aurEff->GetTotalTicks()) * 0.9f + 0.1f) * 10000 * 2 / 3);
        GetTarget()->CastCustomSpell(triggerSpell, SPELLVALUE_RADIUS_MOD, mod, (Unit*)nullptr, TRIGGERED_FULL_MASK, nullptr, aurEff);
    }

    void Register() override
    {
        OnEffectPeriodic += AuraEffectPeriodicFn(spell_broggok_poison_cloud::PeriodicTick, EFFECT_0, SPELL_AURA_PERIODIC_TRIGGER_SPELL);
    }
};

void AddSC_boss_broggok()
{
    RegisterBloodFurnaceCreatureAI(boss_broggok);
    RegisterSpellScript(spell_broggok_poison_cloud);
    new go_broggok_lever();
}
