#include <a_samp>

CMD:setadmin(playerid, params[])
{
    if(!IsPlayerAdmins(playerid, 5)) return SendClientMessage(playerid, 0xFF4444FF, "No permission.");
    
    new targetid, level;
    if(sscanf(params, "ud", targetid, level)) 
        return SendClientMessage(playerid, 0xFFFFFFFF, "Usage: /setadmin [playerid] [level 0-5]");
    
    if(level < 0 || level > MAX_ADMIN_LEVEL)
        return SendClientMessage(playerid, 0xFF4444FF, "Level harus 0-5.");
    
    gChar[targetid][gActiveSlot[targetid]][ch_admin] = level;
    SaveCharacter(targetid, gActiveSlot[targetid]);
    
    new msg[128];
    format(msg, sizeof(msg), "Admin level %s diset ke %d.", 
        gChar[targetid][gActiveSlot[targetid]][ch_name], level);
    SendClientMessage(playerid, 0x00FF00FF, msg);
    return 1;
}