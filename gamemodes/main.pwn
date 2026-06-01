#include <a_samp>
// #include <fixes>
#include <foreach>
#include <a_mysql>
#include <sscanf2>
#include <zcmd>
#include <cef>
#include <samp-precise-timers>
#include "./module/system/system_define.inc"
#include "./module/system/system_enum.inc"
#include "./module/system/system_variable.inc"
#include "./module/system/system_function.inc"
#include "./module/cmd/player.inc"
#include "./module/cmd/admin.inc"
#include "./module/player/inventory.inc"
main() {}

public OnGameModeInit()
{
    SetGameModeText("IPRP-CEF v1.0");
    MySQL_Connect();

    cef_subscribe("auth:login",    "CEFLogin");
    cef_subscribe("auth:register", "CEFRegister");
    cef_subscribe("char:select",   "CEFCharSelect");
    cef_subscribe("char:create",   "CEFCharCreate");
    cef_subscribe("cef:close",     "OnCEFClose");
    cef_subscribe("hud:ready",     "OnHUDReady");
    LoadMasterItems();
    cef_subscribe("inv:action", "CEFInventoryAction");
    cef_subscribe("inv:ready",  "OnInvReady");

    SetPreciseTimer("HUDTick",  1000,          true, "");
    SetPreciseTimer("NeedTick", NEED_TICK_MS,  true, "");
    SetPreciseTimer("AutoSaveTick", 300000, true, "");

    AddPlayerClass(0, DEFAULT_POS_X, DEFAULT_POS_Y, DEFAULT_POS_Z, DEFAULT_ANGLE, 0,0,0,0,0,0);
    return 1;
}

public OnGameModeExit()
{
    mysql_close(g_db);
    return 1;
}

public CEF_OnPlayerConnect(playerid)
{
    printf("Player %d connected.", playerid);
    ResetPlayerData(playerid);
    GetPlayerName(playerid, gAccount[playerid][acc_ucpName], MAX_PLAYER_NAME);
    gIdleTime[playerid] = 0;
    gTotalTimeInServer[playerid] = 0;
    gLastX[playerid] = 0.0;
    gLastY[playerid] = 0.0;
    gLastZ[playerid] = 0.0;

    if(gSmokeTimer[playerid] != -1) {
        KillTimer(gSmokeTimer[playerid]);
        gSmokeTimer[playerid] = -1;
    }

    return 1;
}

public CEF_OnPlayerDisconnect(playerid, reason)
{
    if(gAccount[playerid][acc_loggedIn] && gSpawned[playerid])
        SaveCharacter_Direct(playerid, gActiveSlot[playerid]);

    if(gSessionId[playerid] != 0) {
        new q[256];
        mysql_format(g_db, q, sizeof(q),
            "UPDATE sessions SET logout_at = NOW(), duration = TIMESTAMPDIFF(SECOND, login_at, NOW()) WHERE id = %d",
            gSessionId[playerid]);
        mysql_query(g_db, q);
        gSessionId[playerid] = 0;
    }
    return 1;
}

public OnCefInitialize(player_id, success)
{
    if(!success) {
        SendClientMessage(player_id, 0xFF4444FF, "CEF plugin tidak ditemukan.");
        Kick(player_id);
        printf("Player %d kicked for reason: Player does not have CEF", player_id);
        return 1;
    }
    new onlineCount = 0;
    foreach(new i : Player) onlineCount++;

    new final_url[128];
    format(final_url, sizeof(final_url), "%s?v=%d", AUTH_BROWSER_URL, random(99999));
    cef_create_browser(player_id, AUTH_BROWSER_ID, final_url, false, true);

    SetTimerEx("SendOnlineToAuth", 250, false, "dd", player_id, onlineCount);
    return 1;
}

public OnCefBrowserCreated(player_id, browser_id, status_code)
{
    printf("[CEF] Browser created: player=%d browser=%d status=%d", player_id, browser_id, status_code);

    if(status_code != 200) {
        printf("[CEF] Browser %d failed with status %d", browser_id, status_code);
        return 1;
    }

    if(browser_id == AUTH_BROWSER_ID) {
        new query[256];
        mysql_format(g_db, query, sizeof(query),
            "SELECT id FROM accounts WHERE ucp_name = '%e' LIMIT 1",
            gAccount[player_id][acc_ucpName]);
        mysql_pquery(g_db, query, "OnAccountCheck", "d", player_id);
    }

    if(browser_id == INV_BROWSER_ID) {
        printf("[CEF] Inventory browser ready for player %d", player_id);
    }

    return 1;
}

public OnPlayerSpawn(playerid)
{
    if(!gAccount[playerid][acc_loggedIn]) return 1;

    new slot = gActiveSlot[playerid];
    SetPlayerSkin        (playerid, gChar[playerid][slot][ch_skin]);
    SetPlayerHealth      (playerid, gChar[playerid][slot][ch_health]);
    SetPlayerArmour      (playerid, gChar[playerid][slot][ch_armour]);
    ResetPlayerMoney     (playerid);
    GivePlayerMoney      (playerid, gChar[playerid][slot][ch_money]);
    SetPlayerInterior    (playerid, gChar[playerid][slot][ch_interior]);
    SetPlayerVirtualWorld(playerid, gChar[playerid][slot][ch_vworld]);

    if(!gIsFirstSpawn[playerid]) {
        SetPlayerPos        (playerid, gChar[playerid][slot][ch_posX], gChar[playerid][slot][ch_posY], gChar[playerid][slot][ch_posZ]);
        SetPlayerFacingAngle(playerid, gChar[playerid][slot][ch_angle]);
    }

    LoadPlayerInventory(playerid);
    gViewingGround[playerid] = -1;
    gInvOpen[playerid]       = false;
    gInvReady[playerid]      = false;

    gSpawned[playerid] = true;
    cef_hide_browser (playerid, AUTH_BROWSER_ID, true);
    cef_focus_browser(playerid, AUTH_BROWSER_ID, false);

    gHUDReady[playerid] = false;
    new final_url2[128];
    format(final_url2, sizeof(final_url2), "%s?v=%d", HUD_BROWSER_URL, random(99999));

    cef_create_browser      (playerid, HUD_BROWSER_ID, final_url2, false, false);
    cef_always_listen_keys  (playerid, HUD_BROWSER_ID, false);
    return 1;
}

public OnPlayerDeath(playerid, killerid, reason)
{
    new slot = gActiveSlot[playerid];
    SaveCharacter(playerid, slot);

    gChar[playerid][slot][ch_deaths]++;
    if(killerid != INVALID_PLAYER_ID) {
        gChar[killerid][gActiveSlot[killerid]][ch_kills]++;
        GivePlayerMoney(killerid, 500);
    }

    gIsFirstSpawn[playerid]         = true;
    gChar[playerid][slot][ch_posX]  = DEFAULT_POS_X;
    gChar[playerid][slot][ch_posY]  = DEFAULT_POS_Y;
    gChar[playerid][slot][ch_posZ]  = DEFAULT_POS_Z;
    gChar[playerid][slot][ch_angle] = DEFAULT_ANGLE;
    gHUDReady[playerid]             = false;
    gSpawned[playerid]              = false;
    return 1;
}

public OnPlayerText(playerid, text[])
{
    new slot = gActiveSlot[playerid];
    if(gAccount[playerid][acc_loggedIn] && gChar[playerid][slot][ch_loaded]) {
        new charName[MAX_PLAYER_NAME];
        format(charName, sizeof(charName), "%s", gChar[playerid][slot][ch_name]);
        
        new msg[144];
        format(msg, sizeof(msg), "%s: %s", charName, text);
        SendClientMessageToAll(0xFFFFFFFF, msg);
        return 0;
    }
    return 1;
}

public OnPlayerRequestSpawn(playerid)
{
    if(!gAccount[playerid][acc_loggedIn]) {
        SetPreciseTimer("KickAfterBan", 500, false, "d", playerid);
    }
    return 1;
}

public OnPlayerRequestClass(playerid, classid)
{
    return 1;
}