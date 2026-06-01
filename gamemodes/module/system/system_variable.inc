new gAccount[MAX_PLAYERS][E_ACCOUNT];
new gChar[MAX_PLAYERS][MAX_CHAR_SLOTS][E_CHARACTER];
new gActiveSlot[MAX_PLAYERS];
new gSessionId[MAX_PLAYERS];
new bool:gSpawned[MAX_PLAYERS];
new bool:gIsFirstSpawn[MAX_PLAYERS];
new bool:gPendingCreate[MAX_PLAYERS];
new bool:gHUDReady[MAX_PLAYERS];
new gLoginAttempts[MAX_PLAYERS];
new gLoginBanTime[MAX_PLAYERS];
new gTmpName[MAX_PLAYERS][MAX_PLAYER_NAME];
new gTmpDob[MAX_PLAYERS][12];
new gTmpSkin[MAX_PLAYERS];

new Float:gLastX[MAX_PLAYERS];
new Float:gLastY[MAX_PLAYERS];
new Float:gLastZ[MAX_PLAYERS];
new gIdleTime[MAX_PLAYERS];
new gTotalTimeInServer[MAX_PLAYERS];
new gSmokeCount[MAX_PLAYERS];
new gSmokeTimer[MAX_PLAYERS] = {-1};
new gTmpDiscordCode[MAX_PLAYERS][13];
new gTmpPwd[MAX_PLAYERS][65];

new gItems[256][E_ITEM];
new gItemCount;

new gPlayerItems[MAX_PLAYERS][MAX_INV_SLOTS][E_PLAYER_ITEM];
new bool:gInvOpen[MAX_PLAYERS];
new bool:gInvReady[MAX_PLAYERS];

new gGroundItems[MAX_GROUND_ITEMS][E_GROUND_ITEM];

// ground item yang lagi dilihat player (secondary grid)
new gViewingGround[MAX_PLAYERS]; // index ke gGroundItems, -1 = none
new gTmpInvData[MAX_PLAYERS][2048];
new MySQL:g_db;