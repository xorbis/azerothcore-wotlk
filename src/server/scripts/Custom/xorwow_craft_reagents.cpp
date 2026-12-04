/*
 * XorWoW: profession recipes take their reagents from the bags first, then the personal bank, then the
 * guild bank tabs the crafter may withdraw from, wherever the crafter stands.
 *
 * The core asks Spell::XorWoWExtraReagents when the bags fall short (Spell::CheckItems, and the missing
 * item named in the "Missing reagent" error) and calls Spell::XorWoWTakeGuildReagents for what the bags
 * and the bank could not cover (Spell::TakeReagents; DestroyItemCount already empties the bags before the
 * bank). Only player-crafted profession recipes (primary and secondary skill lines) are covered: other
 * spells with reagents (portals, Rebirth, ...) and every bot keep the stock bags-only rule.
 *
 * Guild bank rules: only tabs the rank may view, and the rank's withdrawals per day per tab. A stack
 * costs one withdrawal the first time a crafter takes from it, like taking it out of the vault would;
 * crafting on from that stack costs nothing more until the guild's daily reset (when the member's
 * withdrawal count for the tab drops back). Stacks already paid for go first, then the biggest stacks,
 * tab by tab. Every take is in the tab's log as a withdrawal by the crafter, and anyone looking at
 * the tab sees the stack shrink.
 *
 * The client refuses to cast at all while its bags lack a reagent (Wow.exe 0x8091d0, called from the
 * cast at 0x80D447) and "Create All" stops at what the bags hold (0x5DAC9C): scripts\patch-wow-exe.ps1
 * removes both, and the XorWoW addon's TradeSkill.lua shows the counts with the bank and the guild bank.
 *
 * Protocol: addon messages, prefix "XorWoW", whispered by the addon to its own player, answered the same way.
 *   "CRAFT;Q;id,id,..."            how many of these items the bank and the guild bank add
 *       -> "CRAFT;C;id:bank:guild,..."   one or more messages, each entry stands alone
 * Bots never get an answer.
 */

#include "Chat.h"
#include "DataMap.h"
#include "DBCStores.h"
#include "Guild.h"
#include "Item.h"
#include "Log.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "Spell.h"
#include "SpellInfo.h"
#include "SpellMgr.h"
#include "StringConvert.h"
#include "StringFormat.h"
#include "Tokenize.h"
#include "WorldPacket.h"
#include "WorldSession.h"

#include <algorithm>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

namespace
{
    constexpr char ADDON_PREFIX[] = "XorWoW";
    constexpr size_t MAX_BODY = 230;      // an addon message is 255 bytes with the prefix
    constexpr size_t MAX_QUERY = 64;      // item ids answered per query message
    constexpr char CHARGES_KEY[] = "xorwow_craft_reagents";

    // Crafts run in the map threads, side by side, and two guild members may draw on the same tab at
    // once. Guild bank packets are handled in the world thread, which never runs during the map update.
    std::mutex guildBankLock;

    // The guild bank stacks this player already paid a withdrawal for: item guid -> the tab, and the
    // member's withdrawal count for that tab right after paying. A lower count means the daily reset.
    struct Charges : DataMap::Base
    {
        struct Paid
        {
            uint8 tab;
            int32 withdrawn;
        };
        std::unordered_map<ObjectGuid::LowType, Paid> stacks;
    };

    struct Stack
    {
        uint8 tab;
        uint8 slot;
        uint32 count;
        bool paid;
    };

    bool IsProfessionRecipe(SpellInfo const* spellInfo)
    {
        SkillLineAbilityMapBounds const bounds = sSpellMgr->GetSkillLineAbilityMapBounds(spellInfo->Id);
        for (auto itr = bounds.first; itr != bounds.second; ++itr)
            if (SkillLineEntry const* skill = sSkillLineStore.LookupEntry(itr->second->SkillLine))
                if (skill->categoryId == SKILL_CATEGORY_PROFESSION || skill->categoryId == SKILL_CATEGORY_SECONDARY)
                    return true;
        return false;
    }

    bool Covers(Player* player)
    {
        return player && player->GetSession() && !player->GetSession()->IsBot();
    }

    bool IsPaid(Player* player, Guild* guild, Item const* item, uint8 tab)
    {
        Charges* charges = player->CustomData.Get<Charges>(CHARGES_KEY);
        if (!charges)
            return false;
        auto itr = charges->stacks.find(item->GetGUID().GetCounter());
        if (itr == charges->stacks.end())
            return false;
        Guild::Member const* member = guild->GetMember(player->GetGUID());
        if (itr->second.tab != tab || !member || member->GetBankWithdrawValue(tab) < itr->second.withdrawn)
        {
            charges->stacks.erase(itr);
            return false;
        }
        return true;
    }

    // The stacks of the item this player may use, in the order they are taken (caller holds the lock).
    std::vector<Stack> UsableStacks(Player* player, Guild* guild, uint32 itemId)
    {
        std::vector<Stack> usable;
        for (uint8 tab = 0; tab < guild->XorWoWBankTabCount(); ++tab)
        {
            if (!guild->MemberHasTabRights(player->GetGUID(), tab, GUILD_BANK_RIGHT_VIEW_TAB))
                continue;

            std::vector<Stack> unpaid;
            for (uint8 slot = 0; slot < GUILD_BANK_MAX_SLOTS; ++slot)
            {
                Item* item = guild->XorWoWBankItem(tab, slot);
                if (!item || item->GetEntry() != itemId)
                    continue;
                if (IsPaid(player, guild, item, tab))
                    usable.push_back({ tab, slot, item->GetCount(), true });
                else
                    unpaid.push_back({ tab, slot, item->GetCount(), false });
            }

            std::stable_sort(unpaid.begin(), unpaid.end(), [](Stack const& a, Stack const& b) { return a.count > b.count; });
            int32 const remaining = guild->XorWoWRemainingWithdrawals(player->GetGUID(), tab);
            if (remaining > 0 && unpaid.size() > size_t(remaining))
                unpaid.resize(remaining);
            else if (remaining <= 0)
                unpaid.clear();
            usable.insert(usable.end(), unpaid.begin(), unpaid.end());
        }
        // paid stacks first, keeping the tab order within each group
        std::stable_partition(usable.begin(), usable.end(), [](Stack const& s) { return s.paid; });
        return usable;
    }

    uint32 GuildCount(Player* player, uint32 itemId)
    {
        Guild* guild = player->GetGuild();
        if (!guild)
            return 0;
        std::lock_guard<std::mutex> guard(guildBankLock);
        uint32 total = 0;
        for (Stack const& stack : UsableStacks(player, guild, itemId))
            total += stack.count;
        return total;
    }

    uint32 BankCount(Player* player, uint32 itemId)
    {
        return player->GetItemCount(itemId, true) - player->GetItemCount(itemId, false);
    }

    uint32 ExtraReagents(Player* player, SpellInfo const* spellInfo, uint32 itemId)
    {
        if (!Covers(player) || !spellInfo || !IsProfessionRecipe(spellInfo))
            return 0;
        return BankCount(player, itemId) + GuildCount(player, itemId);
    }

    void TakeGuildReagents(Player* player, SpellInfo const* spellInfo, uint32 itemId, uint32 count)
    {
        Guild* guild = player->GetGuild();
        if (!guild)
            return;

        std::lock_guard<std::mutex> guard(guildBankLock);
        for (Stack const& stack : UsableStacks(player, guild, itemId))
        {
            if (!count)
                break;
            Item* item = guild->XorWoWBankItem(stack.tab, stack.slot);
            if (!item)
                continue;
            ObjectGuid::LowType const itemGuid = item->GetGUID().GetCounter();
            uint32 const take = std::min(count, item->GetCount());
            bool const lastOfStack = take == item->GetCount();
            if (!guild->XorWoWConsumeBankItem(player, stack.tab, stack.slot, take, !stack.paid))
                continue;
            count -= take;

            Charges* charges = player->CustomData.GetDefault<Charges>(CHARGES_KEY);
            if (lastOfStack)
                charges->stacks.erase(itemGuid);
            else if (!stack.paid)
            {
                Guild::Member const* member = guild->GetMember(player->GetGUID());
                charges->stacks[itemGuid] = { stack.tab, member ? member->GetBankWithdrawValue(stack.tab) : 0 };
            }
        }

        // Each reagent is checked on its own, so two reagents that both need a new stack from a tab with
        // one withdrawal left both pass the check, and the second comes up short here (once).
        if (count)
            LOG_WARN("module", "XorWoW craft reagents: {} was {} short of item {} for spell {}",
                player->GetName(), count, itemId, spellInfo ? spellInfo->Id : 0);
    }

    void Send(Player* player, std::string const& body)
    {
        WorldPacket data;
        ChatHandler::BuildChatPacket(data, CHAT_MSG_WHISPER, LANG_ADDON, player, player,
            Acore::StringFormat("{}\tCRAFT;{}", ADDON_PREFIX, body));
        player->SendDirectMessage(&data);
    }

    void Answer(Player* player, std::string_view list)
    {
        std::string body = "C;";
        size_t answered = 0;
        bool any = false;
        for (std::string_view token : Acore::Tokenize(list, ',', false))
        {
            if (++answered > MAX_QUERY)
                break;
            uint32 const itemId = Acore::StringTo<uint32>(token).value_or(0);
            if (!itemId)
                continue;
            std::string const entry = Acore::StringFormat("{}:{}:{}", itemId, BankCount(player, itemId), GuildCount(player, itemId));
            if (body.size() + entry.size() + 1 > MAX_BODY)
            {
                Send(player, body);
                body = "C;";
                any = false;
            }
            body += (any ? "," : "") + entry;
            any = true;
        }
        if (any)
            Send(player, body);
    }
}

class xorwow_craft_reagents_playerscript : public PlayerScript
{
public:
    xorwow_craft_reagents_playerscript() : PlayerScript("xorwow_craft_reagents_playerscript",
        { PLAYERHOOK_CAN_PLAYER_USE_PRIVATE_CHAT }) { }

    bool OnPlayerCanUseChat(Player* player, uint32 type, uint32 lang, std::string& msg, Player* receiver) override
    {
        if (lang != LANG_ADDON || type != CHAT_MSG_WHISPER || receiver != player)
            return true;

        std::string const prefix = Acore::StringFormat("{}\tCRAFT;", ADDON_PREFIX);
        if (msg.rfind(prefix, 0) != 0)
            return true;

        std::string_view const body = std::string_view(msg).substr(prefix.size());
        if (Covers(player) && body.rfind("Q;", 0) == 0)
            Answer(player, body.substr(2));
        return false;
    }
};

void AddSC_xorwow_craft_reagents()
{
    new xorwow_craft_reagents_playerscript();
    Spell::XorWoWExtraReagents = ExtraReagents;
    Spell::XorWoWTakeGuildReagents = TakeGuildReagents;
}
