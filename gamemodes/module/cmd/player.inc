CMD:sethp(playerid, params[])
{
    new targetid; 
    new Float:hp;
    if(sscanf(params, "uf", targetid, hp)) {
        return SendClientMessage(playerid, 0xFF4444FF, "Usage: /sethp [playerid] [amount]");
    }
    
    if(!IsPlayerConnected(targetid)) {
        return SendClientMessage(playerid, 0xFF4444FF, "Player tidak ditemukan.");
    }

    if(hp < 0.0 || hp > 100.0) {
        return SendClientMessage(playerid, 0xFF4444FF, "Health harus di antara 0.0 dan 100.0.");
    }

    SetPlayerHealth(targetid, hp);
    SendClientMessage(playerid, 0xFF44FF44, "Player telah disembuhkan.");
    return 1;
}

CMD:setarmour(playerid, params[])
{
    new targetid; 
    new Float:armor;
    if(sscanf(params, "uf", targetid, armor)) {
        return SendClientMessage(playerid, 0xFF4444FF, "Usage: /setarmour [playerid] [amount]");
    }
    
    if(!IsPlayerConnected(targetid)) {
        return SendClientMessage(playerid, 0xFF4444FF, "Player tidak ditemukan.");
    }

    if(armor < 0.0 || armor > 100.0) {
        return SendClientMessage(playerid, 0xFF4444FF, "Armour harus di antara 0.0 dan 100.0.");
    }

    SetPlayerArmour(targetid, armor);
    SendClientMessage(playerid, 0xFF44FF44, "Armour player telah diatur.");
    return 1;
}

CMD:settp(playerid, params[])
{
    new targetid;
    new Float:x, Float:y, Float:z; // PERBAIKAN: Semua koordinat wajib diberi tag Float:
    if(sscanf(params, "ufff", targetid, x, y, z)) {
        return SendClientMessage(playerid, 0xFF4444FF, "Usage: /settp [playerid] [x] [y] [z]");
    }
    
    if(!IsPlayerConnected(targetid)) {
        return SendClientMessage(playerid, 0xFF4444FF, "Player tidak ditemukan.");
    }

    SetPlayerPos(targetid, x, y, z);
    SendClientMessage(playerid, 0xFF44FF44, "Player telah dipindahkan.");
    return 1;
}

CMD:setthirst(playerid, params[])
{
    new targetid;
    new amount;
    if(sscanf(params, "ui", targetid, amount)) { // PERBAIKAN: Menggunakan 'ui' karena amount adalah Integer
        return SendClientMessage(playerid, 0xFF4444FF, "Usage: /setthirst [playerid] [amount]");
    }
    
    if(!IsPlayerConnected(targetid)) {
        return SendClientMessage(playerid, 0xFF4444FF, "Player tidak ditemukan.");
    }

    if(amount < 0 || amount > 100) {
        return SendClientMessage(playerid, 0xFF4444FF, "Thirst harus di antara 0 dan 100.");
    }

    gChar[targetid][gActiveSlot[targetid]][ch_thirst] = amount;
    SendClientMessage(playerid, 0xFF44FF44, "Thirst player telah diatur.");
    return 1;
}

CMD:sethungry(playerid, params[])
{
    new targetid;
    new amount;
    if(sscanf(params, "ui", targetid, amount)) { // PERBAIKAN: Menggunakan 'ui'
        return SendClientMessage(playerid, 0xFF4444FF, "Usage: /sethungry [playerid] [amount]");
    }
    
    if(!IsPlayerConnected(targetid)) {
        return SendClientMessage(playerid, 0xFF4444FF, "Player tidak ditemukan.");
    }

    if(amount < 0 || amount > 100) {
        return SendClientMessage(playerid, 0xFF4444FF, "Hungry harus di antara 0 dan 100.");
    }

    gChar[targetid][gActiveSlot[targetid]][ch_hungry] = amount;
    SendClientMessage(playerid, 0xFF44FF44, "Hungry player telah diatur.");
    return 1;
}

CMD:setstress(playerid, params[])
{
    new targetid;
    new amount;
    if(sscanf(params, "ui", targetid, amount)) { // PERBAIKAN: Menggunakan 'ui'
        return SendClientMessage(playerid, 0xFF4444FF, "Usage: /setstress [playerid] [amount]");
    }
    
    if(!IsPlayerConnected(targetid)) {
        return SendClientMessage(playerid, 0xFF4444FF, "Player tidak ditemukan.");
    }

    if(amount < 0 || amount > 100) {
        return SendClientMessage(playerid, 0xFF4444FF, "Stress harus di antara 0 dan 100.");
    }

    gChar[targetid][gActiveSlot[targetid]][ch_stress] = amount;
    SendClientMessage(playerid, 0xFF44FF44, "Stress player telah diatur.");
    return 1;
}

CMD:smoke(playerid, params[])
{
    if(!gSpawned[playerid]) return SendClientMessage(playerid, 0xFF4444FF, "Kamu belum spawn.");
    
    if(gSmokeTimer[playerid] != -1) {
        return SendClientMessage(playerid, 0xFF4444FF, "Kamu sedang merokok!");
    }

    SendClientMessage(playerid, 0xFFFF00FF, "Kamu mulai menyalakan rokok...");
    
    gSmokeCount[playerid] = 0; // Reset hitungan dari 0
    
    ApplyAnimation(playerid, "ped", "Smoke_in_carpass_Smoke_in_car", 4.1, 0, 0, 0, 0, 0, 1);    
    new slot = gActiveSlot[playerid];
    gChar[playerid][slot][ch_stress] = (gChar[playerid][slot][ch_stress] >= 5) ? (gChar[playerid][slot][ch_stress] - 5) : 0;

    gSmokeTimer[playerid] = SetPreciseTimer("OnPlayerSmokeTick", 3000, true, "d", playerid);

    return 1;
}

CMD:setmoney(playerid, params[])
{
    new targetid;
    new amount;
    if(sscanf(params, "ui", targetid, amount)) {
        return SendClientMessage(playerid, 0xFF4444FF, "Usage: /setstress [playerid] [amount]");
    }
    
    if(!IsPlayerConnected(targetid)) {
        return SendClientMessage(playerid, 0xFF4444FF, "Player tidak ditemukan.");
    }

    if(amount < 0 || amount > 100) {
        return SendClientMessage(playerid, 0xFF4444FF, "Stress harus di antara 0 dan 100.");
    }

    gChar[targetid][gActiveSlot[targetid]][ch_money] = amount;
    SendClientMessage(playerid, 0xFF44FF44, "Stress player telah diatur.");
    return 1;
}

CMD:inv(playerid, params[])
{
    if(!gSpawned[playerid]) return 1;
    if(gInvOpen[playerid]) CloseInventory(playerid);
    else OpenInventory(playerid);
    return 1;
}