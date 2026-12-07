/*
 * XorWoW: inside a raid instance, Bloodlust (2825) and Heroism (32182) are cast by human players only.
 *
 * Bots (random bots and bot-played alts alike, WorldSession::IsBot) fail the cast check there, so the
 * raid's one big cooldown is the players' call. Playerbots tests every spell with Spell::CheckCast before
 * it casts, so the bots simply stop picking it in raids; outside raid instances nothing changes.
 */

#include "Map.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "WorldSession.h"

namespace
{
    constexpr uint32 SPELL_BLOODLUST = 2825;
    constexpr uint32 SPELL_HEROISM = 32182;
}

class xorwow_raid_bloodlust : public AllSpellScript
{
public:
    xorwow_raid_bloodlust() : AllSpellScript("xorwow_raid_bloodlust", { ALLSPELLHOOK_ON_SPELL_CHECK_CAST }) { }

    void OnSpellCheckCast(Spell* spell, bool /*strict*/, SpellCastResult& res) override
    {
        if (res != SPELL_CAST_OK)
            return;

        uint32 const spellId = spell->GetSpellInfo()->Id;
        if (spellId != SPELL_BLOODLUST && spellId != SPELL_HEROISM)
            return;

        Player* player = spell->GetCaster() ? spell->GetCaster()->ToPlayer() : nullptr;
        if (!player || !player->GetSession() || !player->GetSession()->IsBot())
            return;

        if (player->GetMap() && player->GetMap()->IsRaid())
            res = SPELL_FAILED_NOT_HERE;
    }
};

void AddSC_xorwow_raid_bloodlust()
{
    new xorwow_raid_bloodlust();
}
