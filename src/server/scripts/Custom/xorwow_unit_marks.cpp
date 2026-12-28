/*
 * XorWoW: what the XorWoW addon needs for its unit marks - a small icon on name plates and in unit
 * tooltips for bots, alts played by the bot AI ("altbots") and creatures that drop an XorWoW TCG card.
 * They replace the old " *" / " @" name suffixes; the client cannot tell a bot from a player by itself.
 *
 * Protocol: addon messages, prefix "XorWoW", whispered by the addon to its own player (swallowed here),
 * answered the same way:
 *   "MARK;Q;Name,Name,..."  which of these online characters are bots
 *       -> "MARK;R;Name=*,Name=@,Name"   '*' bot, '@' altbot, no mark: a player, offline or unknown
 *          (the names exactly as asked; split over several messages when long)
 *   "MARK;S;Name,Name,..."  the same, with the spec of each bot and altbot
 *       -> "MARK;S;Name=*8.1,Name=@11.2,Name=@,Name"  mark, then class id '.' talent tree (0-2, most points spent; 3: a feral druid playing cat);
 *          the mark alone when no talent point is spent yet
 *   "MARK;W;Name,Name,..."  the spec of every online character, players too (the /who Spec column)
 *       -> "MARK;W;Name=8.1,Name"         class id '.' talent tree; the name alone when offline or no point spent
 *   "MARK;C" / "MARK;C;<version>"  the names of the creatures that drop a card; the addon keeps the
 *                           list it got last with its version and sends that version along
 *       -> "MARK;V;<version>"             the addon's list is the current one, nothing else follows
 *       -> "MARK;C;Name,Name,..." x N, then "MARK;V;<version>;<count>"   the whole list (as many messages
 *          as it takes), its version and how many names it holds, so a lost message shows
 * Name plates only show a name, so creatures are matched by name: every creature whose loot table holds
 * a card (items 261001-261999), read once at startup. Its version is a hash of the names, so it only
 * changes when the list does.
 */

#include "Chat.h"
#include "DatabaseEnv.h"
#include "Log.h"
#include "ObjectAccessor.h"
#include "ObjectMgr.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "StringFormat.h"
#include "WorldPacket.h"
#include "WorldSession.h"

#include <string>
#include <vector>

namespace
{
    constexpr char ADDON_PREFIX[] = "XorWoW";
    constexpr size_t MAX_BODY = 230;      // an addon message is 255 bytes with the prefix
    constexpr size_t MAX_ASKED = 40;      // names per question; the addon asks for fewer
    constexpr size_t MAX_NAME = 48;       // bytes; character names are 12 letters

    std::vector<std::string> cardCreatures;
    std::string cardVersion;              // 8 hex digits, FNV-1a of the names joined by ','

    void Send(Player* player, std::string const& body)
    {
        WorldPacket data;
        ChatHandler::BuildChatPacket(data, CHAT_MSG_WHISPER, LANG_ADDON, player, player, Acore::StringFormat("{}\tMARK;{}", ADDON_PREFIX, body));
        player->SendDirectMessage(&data);
    }

    // Sends "<head>;item,item,..." in as many messages as the items need.
    void SendList(Player* player, std::string const& head, std::vector<std::string> const& items)
    {
        std::string body;
        for (std::string const& item : items)
        {
            if (!body.empty() && body.size() + 1 + item.size() > MAX_BODY)
            {
                Send(player, head + ";" + body);
                body.clear();
            }
            if (!body.empty())
                body += ',';
            body += item;
        }
        if (!body.empty())
            Send(player, head + ";" + body);
    }

    constexpr uint32 DRUID_TREE_FERAL = 1;
    constexpr uint32 DRUID_TREE_CAT = 3;           // not a real tree: a feral druid that is not a bear
    constexpr uint32 SPELL_THICK_HIDE_RANK_3 = 16931;

    // A feral druid plays bear: a bot by its AI's strategies (tank or not), anyone else by the rule
    // mod-playerbots picks a new bot's strategy with - Thick Hide at rank 3.
    bool IsBear(Player* target)
    {
        int tank = Player::XorWoWBotTank ? Player::XorWoWBotTank(target) : -1;
        if (tank >= 0)
            return tank == 1;
        return target->HasAura(SPELL_THICK_HIDE_RANK_3);
    }

    // "<class>.<tree>" for a character with talent points spent, else "". A feral druid that is not a
    // bear gets tree 3, so the addon shows a cat.
    std::string Spec(Player* target)
    {
        if (target->CalculateTalentsPoints() <= target->GetFreeTalentPoints())
            return "";
        uint32 tree = target->GetMostPointsTalentTree();
        if (target->getClass() == CLASS_DRUID && tree == DRUID_TREE_FERAL && !IsBear(target))
            tree = DRUID_TREE_CAT;
        return Acore::StringFormat("{}.{}", target->getClass(), tree);
    }

    // kind: 'R' marks, 'S' marks with the specs of bots and altbots, 'W' the specs of everyone
    void Answer(Player* player, std::string const& names, char kind)
    {
        std::vector<std::string> answers;
        size_t start = 0;
        while (start <= names.size() && answers.size() < MAX_ASKED)
        {
            size_t end = names.find(',', start);
            if (end == std::string::npos)
                end = names.size();
            std::string asked = names.substr(start, end - start);
            start = end + 1;
            if (asked.empty() || asked.size() > MAX_NAME || asked.find_first_of(";=") != std::string::npos)
                continue;

            std::string name = asked;
            char mark = 0;
            std::string spec;
            if (normalizePlayerName(name))
                if (Player* target = ObjectAccessor::FindPlayerByName(name, false))
                {
                    mark = target->GetSession()->GetBotNameMark();
                    if (kind == 'W' || (mark && kind == 'S'))
                        spec = Spec(target);
                }
            if (kind == 'W')
                answers.push_back(spec.empty() ? asked : asked + '=' + spec);
            else
                answers.push_back(mark ? asked + '=' + mark + spec : asked);
        }
        SendList(player, std::string(1, kind), answers);
    }
}

class xorwow_unit_marks_playerscript : public PlayerScript
{
public:
    xorwow_unit_marks_playerscript() : PlayerScript("xorwow_unit_marks_playerscript", { PLAYERHOOK_CAN_PLAYER_USE_PRIVATE_CHAT }) { }

    bool OnPlayerCanUseChat(Player* player, uint32 type, uint32 lang, std::string& msg, Player* receiver) override
    {
        if (lang != LANG_ADDON || type != CHAT_MSG_WHISPER || receiver != player)
            return true;

        std::string const prefix = Acore::StringFormat("{}\tMARK;", ADDON_PREFIX);
        if (msg.rfind(prefix, 0) != 0)
            return true;

        if (!player->GetSession()->IsBot())
        {
            std::string const body = msg.substr(prefix.size());
            if (body == "C" || body.rfind("C;", 0) == 0)
            {
                if (body.size() > 2 && body.substr(2) == cardVersion)
                    Send(player, "V;" + cardVersion);
                else
                {
                    SendList(player, "C", cardCreatures);
                    Send(player, Acore::StringFormat("V;{};{}", cardVersion, cardCreatures.size()));
                }
            }
            else if (body.rfind("Q;", 0) == 0)
                Answer(player, body.substr(2), 'R');
            else if (body.rfind("S;", 0) == 0)
                Answer(player, body.substr(2), 'S');
            else if (body.rfind("W;", 0) == 0)
                Answer(player, body.substr(2), 'W');
        }
        return false;
    }
};

class xorwow_unit_marks_worldscript : public WorldScript
{
public:
    xorwow_unit_marks_worldscript() : WorldScript("xorwow_unit_marks_worldscript", { WORLDHOOK_ON_STARTUP }) { }

    void OnStartup() override
    {
        cardCreatures.clear();
        if (QueryResult result = WorldDatabase.Query(
            "SELECT DISTINCT ct.`name` FROM `creature_template` ct JOIN `creature_loot_template` l ON l.`Entry` = ct.`lootid` "
            "WHERE ct.`lootid` <> 0 AND l.`Item` BETWEEN 261001 AND 261999 ORDER BY ct.`name`"))
        {
            do
            {
                std::string name = result->Fetch()[0].Get<std::string>();
                if (!name.empty() && name.size() <= MAX_NAME && name.find_first_of(",;") == std::string::npos)
                    cardCreatures.push_back(std::move(name));
            } while (result->NextRow());
        }
        uint32 hash = 2166136261u;
        for (size_t i = 0; i < cardCreatures.size(); ++i)
            for (char c : (i ? "," : "") + cardCreatures[i])
                hash = (hash ^ uint8(c)) * 16777619u;
        cardVersion = Acore::StringFormat("{:08x}", hash);
        LOG_INFO("server.loading", ">> XorWoW unit marks: {} creature names drop an XorWoW TCG card (list version {})", cardCreatures.size(), cardVersion);
    }
};

void AddSC_xorwow_unit_marks()
{
    new xorwow_unit_marks_playerscript();
    new xorwow_unit_marks_worldscript();
}
