/*
 * XorWoW: the Adamantite Shell Machine (item 34504) dispenses 1000 Adamantite Shells per charge
 * instead of 200.
 *
 * The count is the base points of the machine's create-item spell (45171). Patch-Z changes them to
 * 999 (client-patch/patch.json) so the tooltip's "Creates $s1 Adamantite Shells" reads 1000, and the
 * same row reaches spell_dbc; this script pins the count anyway, so a client or spell_dbc row out of
 * step cannot bring 200 back. Spell::DoCreateItem creates `damage` items, so the script sets that
 * value before the stock effect runs (bag checks, partial stacks and the "you create" log stay
 * stock). 1000 is one full stack of shells. Bound by
 * data/sql/custom/db_world/2026_12_05_00_xorwow_adamantite_shell_machine.sql.
 */

#include "ScriptMgr.h"
#include "SpellScript.h"
#include "SpellScriptLoader.h"

namespace
{
    constexpr int32 SHELLS_PER_CHARGE = 1000;
}

class spell_xorwow_adamantite_shell_machine : public SpellScript
{
    PrepareSpellScript(spell_xorwow_adamantite_shell_machine)

    void HandleCreateItem(SpellEffIndex /*effIndex*/)
    {
        SetEffectValue(SHELLS_PER_CHARGE);
    }

    void Register() override
    {
        OnEffectHitTarget += SpellEffectFn(spell_xorwow_adamantite_shell_machine::HandleCreateItem, EFFECT_ALL, SPELL_EFFECT_CREATE_ITEM);
    }
};

void AddSC_xorwow_adamantite_shell_machine()
{
    RegisterSpellScript(spell_xorwow_adamantite_shell_machine);
}
