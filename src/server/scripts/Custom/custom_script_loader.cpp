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

// This is where scripts' loading functions should be declared:
// void MyExampleScript()
void AddSC_xorwow_guild_bank_tab();   // ".guild buytab" - guild bank tabs at the realm's price
void AddSC_xorwow_engineering_arrows();   // engineering bullet recipes make arrows too, ".ammo"
void AddSC_xorwow_stable_slot();   // ".stable buyslot" - stable slots at the realm's price
void AddSC_xorwow_gather_nodes();   // tells the XorWoW addon when a tracked herb or ore reaches the minimap
void AddSC_xorwow_expansion_lock();   // Outland/Northrend open with the level cap (70 / 80)
void AddSC_xorwow_radio();   // the song title for the XorWoW addon's radio button
void AddSC_xorwow_guild_hall();   // the Guildstone's teleport, the "Edit Guild Hall" rank toggle
void AddSC_xorwow_guild_hall_build();   // guild hall build mode: objects placed, moved and refunded
void AddSC_xorwow_guild_hall_offering();   // Golden Offering: the guild hall's coin toss, 1 gold to the guild bank
void AddSC_xorwow_guild_epic_loot();   // guild chat announces a guild member's epic loot
void AddSC_xorwow_account_professions();   // gathering and secondary professions are account-bound
void AddSC_xorwow_account_exploration();   // explored zones are shared by the account
void AddSC_xorwow_account_taxi();   // flight paths are shared by the account
void AddSC_xorwow_account_reputation();   // earned reputation is shared by the account
void AddSC_xorwow_tcg();   // XorWoW TCG: the card game's referee, collections, decks and bets
void AddSC_xorwow_tcg_vendor();   // the guild hall Card Vendor's 15 cards of the day
void AddSC_xorwow_unit_marks();   // the XorWoW addon's bot, altbot and card drop marks on name plates and tooltips
void AddSC_xorwow_item_lock();   // items locked in the bags or bank cannot be sold to a vendor
void AddSC_xorwow_guild_bank_column();   // the guild bank column the XorWoW addon's radio buttons pick for deposits
void AddSC_xorwow_view_distance();   // the XorWoW addon's Graphics slider for how far creatures and objects are seen
void AddSC_xorwow_ghost_return();   // the XorWoW addon's ghost bar: back to the closest spirit healer
void AddSC_xorwow_craft_reagents();   // profession recipes use reagents from the bank and the guild bank too
void AddSC_xorwow_adamantite_shell_machine();   // the Adamantite Shell Machine dispenses 1000 shells per charge
void AddSC_xorwow_raid_bloodlust();   // in raid instances only human players cast Bloodlust / Heroism

// The name of this function should match:
// void Add${NameOfDirectory}Scripts()
void AddCustomScripts()
{
    // MyExampleScript()
    AddSC_xorwow_guild_bank_tab();
    AddSC_xorwow_engineering_arrows();
    AddSC_xorwow_stable_slot();
    AddSC_xorwow_gather_nodes();
    AddSC_xorwow_expansion_lock();
    AddSC_xorwow_radio();
    AddSC_xorwow_guild_hall();
    AddSC_xorwow_guild_hall_build();
    AddSC_xorwow_guild_hall_offering();
    AddSC_xorwow_guild_epic_loot();
    AddSC_xorwow_account_professions();
    AddSC_xorwow_account_exploration();
    AddSC_xorwow_account_taxi();
    AddSC_xorwow_account_reputation();
    AddSC_xorwow_tcg();
    AddSC_xorwow_tcg_vendor();
    AddSC_xorwow_unit_marks();
    AddSC_xorwow_item_lock();
    AddSC_xorwow_guild_bank_column();
    AddSC_xorwow_view_distance();
    AddSC_xorwow_ghost_return();
    AddSC_xorwow_craft_reagents();
    AddSC_xorwow_adamantite_shell_machine();
    AddSC_xorwow_raid_bloodlust();
}
