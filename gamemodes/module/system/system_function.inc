#include <a_samp>
#include <bcrypt>

forward OnAccountCheck(playerid);
forward OnCharLoad(playerid);
forward OnCharNameCheck(playerid);
forward OnCharCreated(playerid);
forward OnDiscordCodeCheck(playerid);
forward OnPasswordHashed(playerid);
forward OnAccountInserted(playerid);
forward OnGetHashForVerify(playerid, inputpwd[]);
forward OnPasswordVerified(playerid, bool:success);
forward OnSessionCreated(playerid);

forward CEFLogin(playerid, params[]);
forward CEFRegister(playerid, params[]);
forward CEFCharSelect(playerid, params[]);
forward CEFCharCreate(playerid, params[]);
forward OnCEFClose(playerid, params[]);
forward OnHUDReady(playerid, params[]);

forward DelayedSpawn(playerid);
forward DoSpawnPlayer(playerid);
forward HUDTick();
forward NeedTick();
forward OnPlayerSmokeTick(playerid);
forward Float:GetPlayerVelocity_Magnitude(playerid);
forward SendOnlineToAuth(playerid, count);
forward AutoSaveTick();
forward KickAfterBan(playerid);
forward DoKick(playerid);

public OnHUDReady(playerid, params[])
{
    gHUDReady[playerid] = true;
    UpdatePlayerHUD(playerid);
    return 1;
}

public OnAccountCheck(playerid)
{
    new rows;
    cache_get_row_count(rows);
    if(rows == 0)
        cef_emit_event(playerid, "auth:init", CEFSTR(gAccount[playerid][acc_ucpName]), CEFSTR("register"));
    else
        cef_emit_event(playerid, "auth:init", CEFSTR(gAccount[playerid][acc_ucpName]), CEFSTR("login"));
    return 1;
}

public CEFLogin(playerid, params[])
{
    if(gAccount[playerid][acc_loggedIn]) return 1;

    if(gLoginBanTime[playerid] > 0 && gettime() < gLoginBanTime[playerid]) {
        new remaining = gLoginBanTime[playerid] - gettime();
        cef_emit_event(playerid, "auth:login_response", CEFINT(4));
        cef_emit_event(playerid, "auth:login_cooldown", CEFINT(remaining));
        return 1;
    }

    new query[256];
    mysql_format(g_db, query, sizeof(query),
        "SELECT id, password FROM accounts WHERE ucp_name = '%e' LIMIT 1",
        gAccount[playerid][acc_ucpName]);
    mysql_pquery(g_db, query, "OnGetHashForVerify", "ds", playerid, params);
    return 1;
}

public OnGetHashForVerify(playerid, inputpwd[])
{
    new rows;
    cache_get_row_count(rows);
    if(rows == 0) {
        cef_emit_event(playerid, "auth:login_response", CEFINT(1));
        return 1;
    }
    new storedHash[BCRYPT_HASH_LENGTH];
    cache_get_value_name(0, "password", storedHash, BCRYPT_HASH_LENGTH);
    cache_get_value_name_int(0, "id", gAccount[playerid][acc_id]);
    bcrypt_check(inputpwd, storedHash, "OnPasswordVerified", "d", playerid);
    return 1;
}

public OnPasswordVerified(playerid)
{
    if(!bcrypt_is_equal()) {
        gLoginAttempts[playerid]++;

        if(gLoginAttempts[playerid] >= 5) {
            gLoginBanTime[playerid] = gettime() + 300; // banned 5 menit
            cef_emit_event(playerid, "auth:login_response", CEFINT(4)); // 4 = temp banned
            SetPreciseTimer("KickAfterBan", 500, false, "d", playerid);
            return 1;
        }

        new attemptsLeft = 5 - gLoginAttempts[playerid];
        cef_emit_event(playerid, "auth:login_response", CEFINT(1));
        cef_emit_event(playerid, "auth:login_attempts", CEFINT(attemptsLeft));
        return 1;
    }

    gLoginAttempts[playerid] = 0;
    gLoginBanTime[playerid]  = 0;

    foreach(new i : Player) {
        if(i == playerid) continue;
        if(gAccount[i][acc_loggedIn] && gAccount[i][acc_id] == gAccount[playerid][acc_id]) {
            cef_emit_event(playerid, "auth:login_response", CEFINT(3)); // 3 = already logged in
            return 1;
        }
    }

    new updq[128];
    mysql_format(g_db, updq, sizeof(updq),
        "UPDATE accounts SET last_login = NOW() WHERE id = %d",
        gAccount[playerid][acc_id]);
    mysql_query(g_db, updq);
    gAccount[playerid][acc_loggedIn] = true;
    new ip[16], sessionQuery[256];
    GetPlayerIp(playerid, ip, sizeof(ip));
    mysql_format(g_db, sessionQuery, sizeof(sessionQuery),
        "INSERT INTO sessions (account_id, char_name, ip, login_at) VALUES (%d, '', '%e', NOW())",
        gAccount[playerid][acc_id], ip);
    mysql_pquery(g_db, sessionQuery, "OnSessionCreated", "d", playerid);
    return 1;
}

public OnSessionCreated(playerid)
{
    gSessionId[playerid] = cache_insert_id();
    new query[256];
    mysql_format(g_db, query, sizeof(query),
        "SELECT * FROM characters WHERE account_id = %d ORDER BY slot ASC",
        gAccount[playerid][acc_id]);
    mysql_pquery(g_db, query, "OnCharLoad", "d", playerid);
    return 1;
}

public CEFRegister(playerid, params[])
{
    if(gAccount[playerid][acc_loggedIn]) return 1;

    new pwd[65], discordCode[13];
    new sepIdx = -1, totalLen = strlen(params);

    for(new i = 0; i < totalLen; i++) {
        if(params[i] == '|' && params[i+1] == '|') { sepIdx = i; break; }
    }
    if(sepIdx == -1) { cef_emit_event(playerid, "auth:register_response", CEFINT(1)); return 1; }

    strmid(pwd, params, 0, sepIdx, sizeof(pwd));
    new codeLen = totalLen - (sepIdx + 2);
    if(codeLen > 12) codeLen = 12;
    strmid(discordCode, params, sepIdx + 2, sepIdx + 2 + codeLen, 13);

    if(strlen(pwd) < 6)         { cef_emit_event(playerid, "auth:register_response", CEFINT(1)); return 1; }
    if(strlen(discordCode) < 4) { cef_emit_event(playerid, "auth:register_response", CEFINT(2)); return 1; }

    format(gTmpPwd[playerid],         65, "%s", pwd);
    format(gTmpDiscordCode[playerid], 13, "%s", discordCode);

    new query[256];
    mysql_format(g_db, query, sizeof(query),
        "SELECT id FROM discord_codes WHERE code = '%e' AND used = 0 AND expires_at > NOW() LIMIT 1",
        discordCode);
    mysql_pquery(g_db, query, "OnDiscordCodeCheck", "d", playerid);
    return 1;
}

public OnDiscordCodeCheck(playerid)
{
    new rows;
    cache_get_row_count(rows);
    if(rows == 0) {
        cef_emit_event(playerid, "auth:register_response", CEFINT(2));
        return 1;
    }
    bcrypt_hash(gTmpPwd[playerid], BCRYPT_COST, "OnPasswordHashed", "d", playerid);
    return 1;
}

public OnPasswordHashed(playerid)
{
    new hash[BCRYPT_HASH_LENGTH];
    bcrypt_get_hash(hash);
    new query[256];
    mysql_format(g_db, query, sizeof(query),
        "INSERT INTO accounts (ucp_name, password) VALUES ('%e', '%e')",
        gAccount[playerid][acc_ucpName], hash);
    mysql_pquery(g_db, query, "OnAccountInserted", "d", playerid);
    return 1;
}

public OnAccountInserted(playerid)
{
    if(mysql_errno(g_db) != 0 || cache_insert_id() == 0) {
        cef_emit_event(playerid, "auth:register_response", CEFINT(1));
        return 1;
    }
    gAccount[playerid][acc_id]       = cache_insert_id();
    gAccount[playerid][acc_loggedIn] = true;

    new query[256];
    mysql_format(g_db, query, sizeof(query),
        "UPDATE discord_codes SET used = 1, used_by_ucp = '%e', used_at = NOW() WHERE code = '%e' AND used = 0",
        gAccount[playerid][acc_ucpName], gTmpDiscordCode[playerid]);
    mysql_query(g_db, query);

    gTmpPwd[playerid][0]         = '\0';
    gTmpDiscordCode[playerid][0] = '\0';

    for(new i = 0; i < MAX_CHAR_SLOTS; i++)
        gChar[playerid][i][ch_loaded] = false;

    cef_emit_event(playerid, "auth:register_response", CEFINT(0));
    cef_emit_event(playerid, "char:slots", CEFSTR("|||"));
    return 1;
}

public OnCharLoad(playerid)
{
    new rows;
    cache_get_row_count(rows);

    for(new i = 0; i < MAX_CHAR_SLOTS; i++) {
        gChar[playerid][i][ch_loaded]  = false;
        gChar[playerid][i][ch_id]      = 0;
        gChar[playerid][i][ch_name][0] = '\0';
    }

    for(new r = 0; r < rows; r++) {
        new slot;
        cache_get_value_name_int(r, "slot", slot);
        if(slot < 0 || slot >= MAX_CHAR_SLOTS) continue;

        cache_get_value_name_int  (r, "id",           gChar[playerid][slot][ch_id]);
        cache_get_value_name      (r, "char_name",    gChar[playerid][slot][ch_name],   MAX_PLAYER_NAME);
        cache_get_value_name      (r, "dob",          gChar[playerid][slot][ch_dob],    12);
        cache_get_value_name_int  (r, "skin",         gChar[playerid][slot][ch_skin]);
        cache_get_value_name_float(r, "health",       gChar[playerid][slot][ch_health]);
        cache_get_value_name_float(r, "armour",       gChar[playerid][slot][ch_armour]);
        cache_get_value_name_float(r, "posx",         gChar[playerid][slot][ch_posX]);
        cache_get_value_name_float(r, "posy",         gChar[playerid][slot][ch_posY]);
        cache_get_value_name_float(r, "posz",         gChar[playerid][slot][ch_posZ]);
        cache_get_value_name_float(r, "angel",        gChar[playerid][slot][ch_angle]);
        cache_get_value_name_int  (r, "interior",     gChar[playerid][slot][ch_interior]);
        cache_get_value_name_int  (r, "virtualworld", gChar[playerid][slot][ch_vworld]);
        cache_get_value_name_int  (r, "level",        gChar[playerid][slot][ch_level]);
        cache_get_value_name_int  (r, "money",        gChar[playerid][slot][ch_money]);
        cache_get_value_name_int  (r, "kills",        gChar[playerid][slot][ch_kills]);
        cache_get_value_name_int  (r, "deaths",       gChar[playerid][slot][ch_deaths]);
        cache_get_value_name_int  (r, "hungry",       gChar[playerid][slot][ch_hungry]);
        cache_get_value_name_int  (r, "thirst",       gChar[playerid][slot][ch_thirst]);
        cache_get_value_name_int  (r, "stress",       gChar[playerid][slot][ch_stress]);
        cache_get_value_name_int(r, "admin", gChar[playerid][slot][ch_admin]);
        gChar[playerid][slot][ch_slot]   = slot;
        gChar[playerid][slot][ch_loaded] = true;
    }

    new slotData[256];
    for(new i = 0; i < MAX_CHAR_SLOTS; i++) {
        if(i > 0) strcat(slotData, "|", sizeof(slotData));
        if(gChar[playerid][i][ch_loaded])
            strcat(slotData, gChar[playerid][i][ch_name], sizeof(slotData));
    }
    cef_emit_event(playerid, "auth:login_response", CEFINT(0));
    cef_emit_event(playerid, "char:slots", CEFSTR(slotData));
    return 1;
}

public CEFCharSelect(playerid, params[])
{
    if(!gAccount[playerid][acc_loggedIn]) return 1;
    new slot = strval(params);
    if(slot < 0 || slot >= MAX_CHAR_SLOTS) return 1;
    if(!gChar[playerid][slot][ch_loaded]) return 1;

    gActiveSlot[playerid]   = slot;
    gIsFirstSpawn[playerid] = false;
    SetPlayerName(playerid, gChar[playerid][slot][ch_name]);
    cef_emit_event(playerid, "char:select_response", CEFINT(0));
    SetPreciseTimer("DelayedSpawn",    1500, false, "d",  playerid);
    new msg[128];
    format(msg, sizeof(msg), "Selamat datang, %s!", gChar[playerid][slot][ch_name]);
    SendClientMessage(playerid, 0x00C6FFFF, msg);

    if(gSessionId[playerid] != 0) {
        new q[256];
        mysql_format(g_db, q, sizeof(q),
            "UPDATE sessions SET char_name = '%e' WHERE id = %d",
            gChar[playerid][slot][ch_name], gSessionId[playerid]);
        mysql_pquery(g_db, q);
    }
    return 1;
}

public CEFCharCreate(playerid, params[])
{
    if(!gAccount[playerid][acc_loggedIn] || gPendingCreate[playerid]) return 1;

    new slot = -1;
    for(new i = 0; i < MAX_CHAR_SLOTS; i++) {
        if(!gChar[playerid][i][ch_loaded]) { slot = i; break; }
    }
    if(slot == -1) { cef_emit_event(playerid, "char:create_response", CEFINT(3)); return 1; }

    new charName[MAX_PLAYER_NAME], dob[12], skinStr[8];
    new i = 0, j = 0, part = 0, totalLen = strlen(params);
    while(i <= totalLen && part < 3) {
        if(params[i] == ';' || params[i] == '\0') {
            switch(part) {
                case 0: charName[j] = '\0';
                case 1: dob[j]      = '\0';
                case 2: skinStr[j]  = '\0';
            }
            part++; j = 0;
        } else {
            switch(part) {
                case 0: if(j < MAX_PLAYER_NAME-1) charName[j++] = params[i];
                case 1: if(j < 11) dob[j++]      = params[i];
                case 2: if(j < 7)  skinStr[j++]  = params[i];
            }
        }
        i++;
    }

    if(strlen(charName) < 3) { cef_emit_event(playerid, "char:create_response", CEFINT(2)); return 1; }

    format(gTmpName[playerid], MAX_PLAYER_NAME, "%s", charName);
    format(gTmpDob[playerid],  12,              "%s", dob);
    gTmpSkin[playerid]       = strval(skinStr);
    gPendingCreate[playerid] = true;

    new query[256];
    mysql_format(g_db, query, sizeof(query),
        "SELECT id FROM characters WHERE char_name = '%e' LIMIT 1", charName);
    mysql_pquery(g_db, query, "OnCharNameCheck", "d", playerid);
    return 1;
}

public OnCharNameCheck(playerid)
{
    new rows;
    cache_get_row_count(rows);
    if(rows > 0) {
        cef_emit_event(playerid, "char:create_response", CEFINT(1));
        gPendingCreate[playerid] = false;
        return 1;
    }

    new slot = -1;
    for(new i = 0; i < MAX_CHAR_SLOTS; i++) {
        if(!gChar[playerid][i][ch_loaded]) { slot = i; break; }
    }
    if(slot == -1) {
        cef_emit_event(playerid, "char:create_response", CEFINT(3));
        gPendingCreate[playerid] = false;
        return 1;
    }

    new query[512];
    mysql_format(g_db, query, sizeof(query),
        "INSERT INTO characters (account_id, slot, char_name, dob, skin, hungry, thirst, stamina, stress) VALUES (%d, %d, '%e', '%e', %d, 100, 100, 100, 0)",
        gAccount[playerid][acc_id], slot,
        gTmpName[playerid], gTmpDob[playerid], gTmpSkin[playerid]);
    mysql_pquery(g_db, query, "OnCharCreated", "d", playerid);
    return 1;
}

public OnCharCreated(playerid)
{
    if(mysql_errno(g_db) != 0 || cache_insert_id() == 0) {
        cef_emit_event(playerid, "char:create_response", CEFINT(2));
        gPendingCreate[playerid] = false;
        return 1;
    }

    new slot = -1;
    for(new i = 0; i < MAX_CHAR_SLOTS; i++) {
        if(!gChar[playerid][i][ch_loaded]) { slot = i; break; }
    }

    gChar[playerid][slot][ch_id]       = cache_insert_id();
    gChar[playerid][slot][ch_slot]     = slot;
    format(gChar[playerid][slot][ch_name], MAX_PLAYER_NAME, "%s", gTmpName[playerid]);
    format(gChar[playerid][slot][ch_dob],  12,              "%s", gTmpDob[playerid]);
    gChar[playerid][slot][ch_skin]     = gTmpSkin[playerid];
    gChar[playerid][slot][ch_health]   = 100.0;
    gChar[playerid][slot][ch_armour]   = 0.0;
    gChar[playerid][slot][ch_posX]     = DEFAULT_POS_X;
    gChar[playerid][slot][ch_posY]     = DEFAULT_POS_Y;
    gChar[playerid][slot][ch_posZ]     = DEFAULT_POS_Z;
    gChar[playerid][slot][ch_angle]    = DEFAULT_ANGLE;
    gChar[playerid][slot][ch_interior] = 0;
    gChar[playerid][slot][ch_vworld]   = 0;
    gChar[playerid][slot][ch_level]    = 1;
    gChar[playerid][slot][ch_money]    = 0;
    gChar[playerid][slot][ch_kills]    = 0;
    gChar[playerid][slot][ch_deaths]   = 0;
    gChar[playerid][slot][ch_hungry]   = 100;
    gChar[playerid][slot][ch_thirst]   = 100;
    gChar[playerid][slot][ch_stamina]  = 100;
    gChar[playerid][slot][ch_stress]   = 0;
    gChar[playerid][slot][ch_admin]    = 0;
    gChar[playerid][slot][ch_loaded]   = true;
    gPendingCreate[playerid]           = false;

    new slotData[256];
    for(new i = 0; i < MAX_CHAR_SLOTS; i++) {
        if(i > 0) strcat(slotData, "|", sizeof(slotData));
        if(gChar[playerid][i][ch_loaded])
            strcat(slotData, gChar[playerid][i][ch_name], sizeof(slotData));
    }
    cef_emit_event(playerid, "char:create_response", CEFINT(0));
    cef_emit_event(playerid, "char:slots", CEFSTR(slotData));
    return 1;
}

public OnCEFClose(playerid, params[])
{
    cef_hide_browser (playerid, AUTH_BROWSER_ID, true);
    cef_focus_browser(playerid, AUTH_BROWSER_ID, false);
    return 1;
}

public DelayedSpawn(playerid)
{
    SetPreciseTimer("DoSpawnPlayer",    100, false, "d",  playerid);
    return 1;
}

public DoSpawnPlayer(playerid)
{
    SetSpawnInfo(playerid, -1,
        gChar[playerid][gActiveSlot[playerid]][ch_skin],
        DEFAULT_POS_X, DEFAULT_POS_Y, DEFAULT_POS_Z, DEFAULT_ANGLE,
        -1, -1, -1, -1, -1, -1);
    SpawnPlayer(playerid);
    return 1;
}

public SendOnlineToAuth(playerid, count)
{
    if(IsPlayerConnected(playerid))
        cef_emit_event(playerid, "auth:setonline", CEFINT(count));
    return 1;
}

public HUDTick()
{
    foreach(new i : Player) {
        if(!gSpawned[i] || !gHUDReady[i]) continue;
        UpdatePlayerHUD(i);
    }
    return 1;
}

public OnPlayerSmokeTick(playerid)
{
    if(!IsPlayerConnected(playerid) || !gSpawned[playerid]) {
        gSmokeTimer[playerid] = -1;
        return 1;
    }

    new slot = gActiveSlot[playerid];
    gSmokeCount[playerid]++;

    if(gSmokeCount[playerid] <= 5) {
        ApplyAnimation(playerid, "ped", "pass_Smoke_in_car", 4.1, 0, 0, 0, 0, 0, 1);
        gChar[playerid][slot][ch_stress] -= 10;
        if(gChar[playerid][slot][ch_stress] < 0) gChar[playerid][slot][ch_stress] = 0;
        SendClientMessage(playerid, 0x00FF00FF, "* Mengisap rokok... Stress kamu berkurang.");
    } else {
        DeletePreciseTimer(gSmokeTimer[playerid]);
        gSmokeTimer[playerid] = -1;
        gSmokeCount[playerid] = 0;
        ClearAnimations(playerid);
        SendClientMessage(playerid, 0x00FFFFFF, "Rokok kamu sudah habis.");
    }
    return 1;
}

public NeedTick()
{
    foreach(new i : Player) {
        if(!gSpawned[i]) continue;

        new slot = gActiveSlot[i];
        gTotalTimeInServer[i]++;

        new Float:cx, Float:cy, Float:cz;
        GetPlayerPos(i, cx, cy, cz);

        if(cx == gLastX[i] && cy == gLastY[i] && cz == gLastZ[i]) {
            gIdleTime[i]++;
            if(gIdleTime[i] >= 300 && gIdleTime[i] % 300 == 0) {
                gChar[i][slot][ch_stress] = min(100, gChar[i][slot][ch_stress] + 10);
                SendClientMessage(i, 0xFFFF4444, "Karaktermu merasa bosan dan stres karena terlalu lama berdiam diri.");
            }
        } else {
            gIdleTime[i] = 0;
        }

        gLastX[i] = cx;
        gLastY[i] = cy;
        gLastZ[i] = cz;

        if(gTotalTimeInServer[i] % HUNGRY_DRAIN_INTERVAL == 0)
            if(gChar[i][slot][ch_hungry] > 0)
                gChar[i][slot][ch_hungry] = max(0, gChar[i][slot][ch_hungry] - 1);

        if(gTotalTimeInServer[i] % THIRST_DRAIN_INTERVAL == 0)
            if(gChar[i][slot][ch_thirst] > 0)
                gChar[i][slot][ch_thirst] = max(0, gChar[i][slot][ch_thirst] - 1);

        if(gChar[i][slot][ch_hungry] == 0 || gChar[i][slot][ch_thirst] == 0)
            gChar[i][slot][ch_stress] = min(100, gChar[i][slot][ch_stress] + STRESS_GAIN);

        if(gChar[i][slot][ch_stress] > 100) gChar[i][slot][ch_stress] = 100;
        if(gChar[i][slot][ch_stress] < 0)   gChar[i][slot][ch_stress] = 0;

        if     (gChar[i][slot][ch_stress] >= 80) SetPlayerDrunkLevel(i, 3000);
        else if(gChar[i][slot][ch_stress] >= 50) SetPlayerDrunkLevel(i, 2500);
        else if(gChar[i][slot][ch_stress] >= 20) SetPlayerDrunkLevel(i, 2000);
        else if(GetPlayerDrunkLevel(i) > 0)      SetPlayerDrunkLevel(i, 0);

        if(gChar[i][slot][ch_hungry] == 0) {
            new Float:hp;
            GetPlayerHealth(i, hp);
            if(hp > STARVE_DMG) SetPlayerHealth(i, hp - STARVE_DMG);
        }

        if(gChar[i][slot][ch_thirst] == 0) {
            new Float:hp;
            GetPlayerHealth(i, hp);
            if(hp > DEHYDRATE_DMG) SetPlayerHealth(i, hp - DEHYDRATE_DMG);
            SendClientMessage(i, 0xFFFF4444, "Karaktermu merasa sangat haus dan mulai kehilangan darah.");
        }
    }
    return 1;
}

public KickAfterBan(playerid)
{
    if(IsPlayerConnected(playerid)) {
        cef_hide_browser(playerid, AUTH_BROWSER_ID, true);
        cef_focus_browser(playerid, AUTH_BROWSER_ID, false);
        Kick(playerid);
    }
    return 1;
}

public DoKick(playerid)
{
    if(IsPlayerConnected(playerid))
        Kick(playerid);
    return 1;
}
stock UpdatePlayerHUD(playerid)
{
    if(!gAccount[playerid][acc_loggedIn] || !gSpawned[playerid] || !gHUDReady[playerid]) return 0;

    new slot = gActiveSlot[playerid];
    new Float:hp, Float:armor;
    GetPlayerHealth(playerid, hp);
    GetPlayerArmour(playerid, armor);
    gChar[playerid][slot][ch_health] = hp;
    gChar[playerid][slot][ch_armour] = armor;

    new data[64];
    format(data, sizeof(data), "%.1f,%.1f,%d,%d,%d",
        hp, armor,
        gChar[playerid][slot][ch_hungry],
        gChar[playerid][slot][ch_thirst],
        gChar[playerid][slot][ch_stress]);
    cef_emit_event(playerid, "hud:update", CEFSTR(data));
    return 1;
}

stock SaveCharacter(playerid, slot)
{
    if(!gChar[playerid][slot][ch_loaded] || gChar[playerid][slot][ch_id] == 0) return 0;

    GetPlayerHealth     (playerid, gChar[playerid][slot][ch_health]);
    GetPlayerArmour     (playerid, gChar[playerid][slot][ch_armour]);
    GetPlayerPos        (playerid, gChar[playerid][slot][ch_posX], gChar[playerid][slot][ch_posY], gChar[playerid][slot][ch_posZ]);
    GetPlayerFacingAngle(playerid, gChar[playerid][slot][ch_angle]);
    gChar[playerid][slot][ch_money]    = GetPlayerMoney(playerid);
    gChar[playerid][slot][ch_interior] = GetPlayerInterior(playerid);
    gChar[playerid][slot][ch_vworld]   = GetPlayerVirtualWorld(playerid);
    gChar[playerid][slot][ch_skin]     = GetPlayerSkin(playerid);

    new query[600];
    mysql_format(g_db, query, sizeof(query),
        "UPDATE characters SET health=%f, armour=%f, posx=%f, posy=%f, posz=%f, angel=%f, \
        interior=%d, virtualworld=%d, skin=%d, level=%d, money=%d, kills=%d, deaths=%d, \
        hungry=%d, thirst=%d, stamina=%d, stress=%d, admin=%d WHERE id=%d",
        gChar[playerid][slot][ch_health],   gChar[playerid][slot][ch_armour],
        gChar[playerid][slot][ch_posX],     gChar[playerid][slot][ch_posY],
        gChar[playerid][slot][ch_posZ],     gChar[playerid][slot][ch_angle],
        gChar[playerid][slot][ch_interior], gChar[playerid][slot][ch_vworld],
        gChar[playerid][slot][ch_skin],     gChar[playerid][slot][ch_level],
        gChar[playerid][slot][ch_money],    gChar[playerid][slot][ch_kills],
        gChar[playerid][slot][ch_deaths],
        gChar[playerid][slot][ch_hungry],   gChar[playerid][slot][ch_thirst],
        gChar[playerid][slot][ch_stamina],  gChar[playerid][slot][ch_stress],
        gChar[playerid][slot][ch_admin],
        gChar[playerid][slot][ch_id]);
    mysql_pquery(g_db, query);
    return 1;
}

stock SaveCharacter_Direct(playerid, slot)
{
    if(!gChar[playerid][slot][ch_loaded] || gChar[playerid][slot][ch_id] == 0) return 0;

    GetPlayerHealth     (playerid, gChar[playerid][slot][ch_health]);
    GetPlayerArmour     (playerid, gChar[playerid][slot][ch_armour]);
    GetPlayerPos        (playerid, gChar[playerid][slot][ch_posX], gChar[playerid][slot][ch_posY], gChar[playerid][slot][ch_posZ]);
    GetPlayerFacingAngle(playerid, gChar[playerid][slot][ch_angle]);
    gChar[playerid][slot][ch_money]    = GetPlayerMoney(playerid);
    gChar[playerid][slot][ch_interior] = GetPlayerInterior(playerid);
    gChar[playerid][slot][ch_vworld]   = GetPlayerVirtualWorld(playerid);
    gChar[playerid][slot][ch_skin]     = GetPlayerSkin(playerid);

    new query[600];
    mysql_format(g_db, query, sizeof(query),
        "UPDATE characters SET health=%f, armour=%f, posx=%f, posy=%f, posz=%f, angel=%f, \
        interior=%d, virtualworld=%d, skin=%d, level=%d, money=%d, kills=%d, deaths=%d, \
        hungry=%d, thirst=%d, stamina=%d, stress=%d, admin=%d WHERE id=%d",
        gChar[playerid][slot][ch_health],   gChar[playerid][slot][ch_armour],
        gChar[playerid][slot][ch_posX],     gChar[playerid][slot][ch_posY],
        gChar[playerid][slot][ch_posZ],     gChar[playerid][slot][ch_angle],
        gChar[playerid][slot][ch_interior], gChar[playerid][slot][ch_vworld],
        gChar[playerid][slot][ch_skin],     gChar[playerid][slot][ch_level],
        gChar[playerid][slot][ch_money],    gChar[playerid][slot][ch_kills],
        gChar[playerid][slot][ch_deaths],
        gChar[playerid][slot][ch_hungry],   gChar[playerid][slot][ch_thirst],
        gChar[playerid][slot][ch_stamina],  gChar[playerid][slot][ch_stress],
        gChar[playerid][slot][ch_admin],
        gChar[playerid][slot][ch_id]);
    mysql_query(g_db, query);
    return 1;
}

stock ResetPlayerData(playerid)
{
    gAccount[playerid][acc_id]         = 0;
    gAccount[playerid][acc_loggedIn]   = false;
    gAccount[playerid][acc_ucpName][0] = '\0';
    gActiveSlot[playerid]              = 0;
    gSpawned[playerid]                 = false;
    gIsFirstSpawn[playerid]            = true;
    gPendingCreate[playerid]           = false;
    gHUDReady[playerid]                = false;
    gTmpName[playerid][0]              = '\0';
    gTmpDob[playerid][0]               = '\0';
    gTmpSkin[playerid]                 = 0;
    gTmpPwd[playerid][0]               = '\0';
    gTmpDiscordCode[playerid][0]       = '\0';
    gSessionId[playerid]               = 0;
    gLoginAttempts[playerid]           = 0;
    gLoginBanTime[playerid]            = 0;
    for(new i = 0; i < MAX_CHAR_SLOTS; i++) {
        gChar[playerid][i][ch_loaded]   = false;
        gChar[playerid][i][ch_id]       = 0;
        gChar[playerid][i][ch_name][0]  = '\0';
        gChar[playerid][i][ch_dob][0]   = '\0';
        gChar[playerid][i][ch_skin]     = 0;
        gChar[playerid][i][ch_health]   = 100.0;
        gChar[playerid][i][ch_armour]   = 0.0;
        gChar[playerid][i][ch_posX]     = DEFAULT_POS_X;
        gChar[playerid][i][ch_posY]     = DEFAULT_POS_Y;
        gChar[playerid][i][ch_posZ]     = DEFAULT_POS_Z;
        gChar[playerid][i][ch_angle]    = DEFAULT_ANGLE;
        gChar[playerid][i][ch_interior] = 0;
        gChar[playerid][i][ch_vworld]   = 0;
        gChar[playerid][i][ch_level]    = 1;
        gChar[playerid][i][ch_money]    = 0;
        gChar[playerid][i][ch_kills]    = 0;
        gChar[playerid][i][ch_deaths]   = 0;
        gChar[playerid][i][ch_hungry]   = 100;
        gChar[playerid][i][ch_thirst]   = 100;
        gChar[playerid][i][ch_stamina]  = 100;
        gChar[playerid][i][ch_stress]   = 0;
        gChar[playerid][i][ch_admin] = 0;
    }
}

stock bool:IsPlayerAdmins(playerid, level = 1)
{
    if(!gSpawned[playerid] || !gAccount[playerid][acc_loggedIn]) return false;
    return gChar[playerid][gActiveSlot[playerid]][ch_admin] >= level;
}

stock GetPlayerAdminLevel(playerid)
{
    if(!gSpawned[playerid]) return 0;
    return gChar[playerid][gActiveSlot[playerid]][ch_admin];
}

public AutoSaveTick()
{
    foreach(new i : Player) {
        if(!gAccount[i][acc_loggedIn] || !gSpawned[i]) continue;
        SaveCharacter(i, gActiveSlot[i]);
    }
    return 1;
}

stock MySQL_Connect(ttl = 3)
{
    print("[MySQL] Menghubungkan...");
    g_db = mysql_connect(MYSQL_HOST, MYSQL_USER, MYSQL_PASS, MYSQL_DBSE);
    if(mysql_errno(g_db) != 0) {
        if(ttl > 1) { print("[MySQL] Gagal, coba ulang..."); return MySQL_Connect(ttl-1); }
        print("[MySQL] Gagal total."); SendRconCommand("exit"); return 0;
    }
    printf("[MySQL] Terhubung! Handle: %d", _:g_db);
    return 1;
}