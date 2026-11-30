/*
 * XorWoW: the XorWoW addon's "Return to the Spirit Healer" bar, shown at the top of the screen
 * while the player is a ghost.
 *
 * The 3.3.5 client has no such button (Blizzard's GhostFrame came with Cataclysm) and its
 * CMSG_RETURN_TO_GRAVEYARD is not handled by the core, so the addon whispers "XorWoW\tGHOST" to its
 * own player (swallowed here) and the ghost is sent to the spirit healer of the graveyard closest
 * to where it stands, as a release would: the same Player::RepopAtGraveyard. Not in battlegrounds
 * or arenas, which have their own spirit guides and timers.
 *
 * The teleport waits for the player's next update rather than running from the chat handler.
 */

#include "DataMap.h"
#include "Map.h"
#include "Player.h"
#include "ScriptMgr.h"
#include "SharedDefines.h"
#include "StringFormat.h"

#include <string>

namespace
{
    constexpr char ADDON_PREFIX[] = "XorWoW";
    constexpr char GHOST_KEY[] = "xorwow-ghost-return";
    constexpr uint32 COOLDOWN_MS = 5000;   // a double click, or a click during the loading screen

    struct GhostReturn : public DataMap::Base
    {
        bool pending = false;
        uint32 cooldown = 0;
    };

    bool CanReturn(Player* player)
    {
        return player->HasPlayerFlag(PLAYER_FLAGS_GHOST) && !player->IsAlive()
            && player->IsInWorld() && !player->IsBeingTeleported()
            && !player->GetMap()->IsBattlegroundOrArena();
    }
}

class xorwow_ghost_return_playerscript : public PlayerScript
{
public:
    xorwow_ghost_return_playerscript() : PlayerScript("xorwow_ghost_return_playerscript", { PLAYERHOOK_CAN_PLAYER_USE_PRIVATE_CHAT, PLAYERHOOK_ON_UPDATE }) { }

    bool OnPlayerCanUseChat(Player* player, uint32 type, uint32 lang, std::string& msg, Player* receiver) override
    {
        if (lang != LANG_ADDON || type != CHAT_MSG_WHISPER || receiver != player)
            return true;
        if (msg != Acore::StringFormat("{}\tGHOST", ADDON_PREFIX))
            return true;

        GhostReturn* ghost = player->CustomData.GetDefault<GhostReturn>(GHOST_KEY);
        if (!ghost->cooldown)
            ghost->pending = true;
        return false;
    }

    void OnPlayerUpdate(Player* player, uint32 diff) override
    {
        GhostReturn* ghost = player->CustomData.Get<GhostReturn>(GHOST_KEY);
        if (!ghost)
            return;
        ghost->cooldown = ghost->cooldown > diff ? ghost->cooldown - diff : 0;
        if (!ghost->pending)
            return;
        ghost->pending = false;
        if (!CanReturn(player))
            return;
        ghost->cooldown = COOLDOWN_MS;
        player->RepopAtGraveyard();
    }
};

void AddSC_xorwow_ghost_return()
{
    new xorwow_ghost_return_playerscript();
}
