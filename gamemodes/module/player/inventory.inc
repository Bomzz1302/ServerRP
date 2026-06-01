#include <a_samp>

forward OnItemsLoaded();
forward OnPlayerItemsLoaded(playerid);
forward OnPlayerItemSaved(playerid, slot);
forward OnGroundItemsLoaded();
forward OnGroundItemDropped(playerid, groundSlot);
forward OnGroundItemPickedUp(playerid, groundSlot);
forward OnGiveItemDone(senderid, targetid);

forward CEFInventoryAction(playerid, params[]);
forward OnInvReady(playerid, params[]);
forward SendInvData(playerid);

// ---------- Global buffers to prevent stack overflow ----------
new gTmpJsonPlayer[1024];
new gTmpJsonGround[1024];
new gTmpCombined[2048];

// ---------- master items ----------
stock LoadMasterItems()
{
    mysql_pquery(g_db,
        "SELECT id,name,icon,weight,max_stack,is_usable,use_effect FROM items ORDER BY id ASC",
        "OnItemsLoaded", "");
}

public OnItemsLoaded()
{
    gItemCount = 0;
    new rows;
    cache_get_row_count(rows);
    for(new r = 0; r < rows && r < 256; r++) {
        cache_get_value_name_int  (r, "id",         gItems[r][itm_id]);
        cache_get_value_name      (r, "name",       gItems[r][itm_name],   64);
        cache_get_value_name      (r, "icon",       gItems[r][itm_icon],   64);
        cache_get_value_name_float(r, "weight",     gItems[r][itm_weight]);
        cache_get_value_name_int  (r, "max_stack",  gItems[r][itm_maxStack]);
        cache_get_value_name_int  (r, "is_usable",  _:gItems[r][itm_usable]);
        cache_get_value_name      (r, "use_effect", gItems[r][itm_effect], 32);
        gItemCount++;
    }
    printf("[INV] %d master items loaded.", gItemCount);
    LoadGroundItems();
}

// ---------- helper: cari item master by id ----------
stock GetItemIndex(itemId)
{
    for(new i = 0; i < gItemCount; i++)
        if(gItems[i][itm_id] == itemId) return i;
    return -1;
}

// ---------- hitung total weight player ----------
stock Float:GetPlayerInvWeight(playerid)
{
    new Float:total = 0.0;
    for(new s = 0; s < MAX_INV_SLOTS; s++) {
        if(gPlayerItems[playerid][s][pi_itemId] == 0) continue;
        new idx = GetItemIndex(gPlayerItems[playerid][s][pi_itemId]);
        if(idx == -1) continue;
        total += gItems[idx][itm_weight] * float(gPlayerItems[playerid][s][pi_count]);
    }
    return total;
}

// ---------- hitung slot terpakai ----------
stock GetUsedSlots(playerid)
{
    new used = 0;
    for(new s = 0; s < MAX_INV_SLOTS; s++)
        if(gPlayerItems[playerid][s][pi_itemId] != 0) used++;
    return used;
}

// ---------- cari slot kosong ----------
stock GetFreeSlot(playerid)
{
    for(new s = 0; s < MAX_INV_SLOTS; s++)
        if(gPlayerItems[playerid][s][pi_itemId] == 0) return s;
    return -1;
}

// ---------- load inventory player dari DB ----------
stock LoadPlayerInventory(playerid)
{
    new charId = gChar[playerid][gActiveSlot[playerid]][ch_id];
    for(new s = 0; s < MAX_INV_SLOTS; s++) {
        gPlayerItems[playerid][s][pi_id]     = 0;
        gPlayerItems[playerid][s][pi_itemId] = 0;
        gPlayerItems[playerid][s][pi_slot]   = s;
        gPlayerItems[playerid][s][pi_count]  = 0;
    }
    new q[256];
    mysql_format(g_db, q, sizeof(q),
        "SELECT id,item_id,slot,count FROM player_items WHERE char_id=%d ORDER BY slot ASC",
        charId);
    mysql_pquery(g_db, q, "OnPlayerItemsLoaded", "d", playerid);
}

public OnPlayerItemsLoaded(playerid)
{
    new rows;
    cache_get_row_count(rows);
    for(new r = 0; r < rows; r++) {
        new slot;
        cache_get_value_name_int(r, "slot", slot);
        if(slot < 0 || slot >= MAX_INV_SLOTS) continue;
        cache_get_value_name_int(r, "id",      gPlayerItems[playerid][slot][pi_id]);
        cache_get_value_name_int(r, "item_id", gPlayerItems[playerid][slot][pi_itemId]);
        cache_get_value_name_int(r, "count",   gPlayerItems[playerid][slot][pi_count]);
        gPlayerItems[playerid][slot][pi_slot] = slot;
    }
    printf("[INV] Player %d inventory loaded.", playerid);
}

// ---------- save satu slot ----------
stock SavePlayerSlot(playerid, slot)
{
    new charId = gChar[playerid][gActiveSlot[playerid]][ch_id];
    new q[256];
    if(gPlayerItems[playerid][slot][pi_itemId] == 0) {
        // kosongkan slot di DB
        mysql_format(g_db, q, sizeof(q),
            "DELETE FROM player_items WHERE char_id=%d AND slot=%d",
            charId, slot);
    } else if(gPlayerItems[playerid][slot][pi_id] == 0) {
        // insert baru
        mysql_format(g_db, q, sizeof(q),
            "INSERT INTO player_items (char_id,item_id,slot,count) VALUES (%d,%d,%d,%d)",
            charId,
            gPlayerItems[playerid][slot][pi_itemId],
            slot,
            gPlayerItems[playerid][slot][pi_count]);
        mysql_pquery(g_db, q, "OnPlayerItemSaved", "dd", playerid, slot);
        return;
    } else {
        mysql_format(g_db, q, sizeof(q),
            "UPDATE player_items SET item_id=%d, count=%d WHERE id=%d",
            gPlayerItems[playerid][slot][pi_itemId],
            gPlayerItems[playerid][slot][pi_count],
            gPlayerItems[playerid][slot][pi_id]);
    }
    mysql_pquery(g_db, q);
}

public OnPlayerItemSaved(playerid, slot)
{
    gPlayerItems[playerid][slot][pi_id] = cache_insert_id();
}

// ---------- build JSON inventory untuk dikirim ke CEF ----------
stock BuildInventoryJSON(playerid, output[], len)
{
    new tmp[512], entry[128];
    format(tmp, sizeof(tmp), "[");
    new bool:first = true;
    for(new s = 0; s < MAX_INV_SLOTS; s++) {
        if(gPlayerItems[playerid][s][pi_itemId] == 0) continue;
        new idx = GetItemIndex(gPlayerItems[playerid][s][pi_itemId]);
        if(idx == -1) continue;
        if(!first) strcat(tmp, ",", sizeof(tmp));
        format(entry, sizeof(entry),
            "{\"slot\":%d,\"id\":%d,\"name\":\"%s\",\"icon\":\"%s\",\"count\":%d,\"weight\":%.2f}",
            s + 1,
            gItems[idx][itm_id],
            gItems[idx][itm_name],
            gItems[idx][itm_icon],
            gPlayerItems[playerid][s][pi_count],
            gItems[idx][itm_weight] * float(gPlayerItems[playerid][s][pi_count]));
        strcat(tmp, entry, sizeof(tmp));
        first = false;
    }
    strcat(tmp, "]", sizeof(tmp));
    format(output, len, "%s", tmp);
}

// ---------- ground items ----------
stock LoadGroundItems()
{
    for(new i = 0; i < MAX_GROUND_ITEMS; i++)
        gGroundItems[i][gi_active] = false;

    mysql_pquery(g_db,
        "SELECT id,item_id,count,posX,posY,posZ,world,interior FROM ground_items",
        "OnGroundItemsLoaded", "");
}

public OnGroundItemsLoaded()
{
    new rows;
    cache_get_row_count(rows);
    for(new r = 0; r < rows && r < MAX_GROUND_ITEMS; r++) {
        gGroundItems[r][gi_active] = true;
        cache_get_value_name_int  (r, "id",       gGroundItems[r][gi_id]);
        cache_get_value_name_int  (r, "item_id",  gGroundItems[r][gi_itemId]);
        cache_get_value_name_int  (r, "count",    gGroundItems[r][gi_count]);
        cache_get_value_name_float(r, "posX",     gGroundItems[r][gi_posX]);
        cache_get_value_name_float(r, "posY",     gGroundItems[r][gi_posY]);
        cache_get_value_name_float(r, "posZ",     gGroundItems[r][gi_posZ]);
        cache_get_value_name_int  (r, "world",    gGroundItems[r][gi_world]);
        cache_get_value_name_int  (r, "interior", gGroundItems[r][gi_interior]);
        SpawnGroundObject(r);
    }
    printf("[INV] %d ground items loaded.", rows);
}

stock SpawnGroundObject(gi)
{
    new idx = GetItemIndex(gGroundItems[gi][gi_itemId]);
    new label[64];
    new itemName[64] = "Item";
    if(idx != -1) format(itemName, sizeof(itemName), "%s", gItems[idx][itm_name]);
    format(label, sizeof(label), "%s (%dx)", itemName, gGroundItems[gi][gi_count]);

    gGroundItems[gi][gi_objectId] = CreateObject(
        ITEM_OBJECT_MODEL,
        gGroundItems[gi][gi_posX],
        gGroundItems[gi][gi_posY],
        gGroundItems[gi][gi_posZ] - 0.9,
        0.0, 0.0, 0.0);

    gGroundItems[gi][gi_labelId] = _:Create3DTextLabel(
        label, ITEM_LABEL_COLOR,
        gGroundItems[gi][gi_posX],
        gGroundItems[gi][gi_posY],
        gGroundItems[gi][gi_posZ] + 0.3,
        5.0, 0, 0);
}

stock DestroyGroundItem(gi)
{
    if(!gGroundItems[gi][gi_active]) return;
    if(gGroundItems[gi][gi_objectId] != -1) {
        DestroyObject(gGroundItems[gi][gi_objectId]);
        gGroundItems[gi][gi_objectId] = -1;
    }
    if(gGroundItems[gi][gi_labelId] != -1) {
        Delete3DTextLabel(Text3D:gGroundItems[gi][gi_labelId]);
        gGroundItems[gi][gi_labelId] = -1;
    }
    new q[128];
    mysql_format(g_db, q, sizeof(q),
        "DELETE FROM ground_items WHERE id=%d", gGroundItems[gi][gi_id]);
    mysql_pquery(g_db, q);
    gGroundItems[gi][gi_active] = false;
}

stock GetFreeGroundSlot()
{
    for(new i = 0; i < MAX_GROUND_ITEMS; i++)
        if(!gGroundItems[i][gi_active]) return i;
    return -1;
}

stock OpenInventory(playerid)
{
    if(gInvOpen[playerid]) {
        printf("[INV] OpenInventory: already open for %d", playerid);
        return;
    }

    new slot = gActiveSlot[playerid];
    new charName[MAX_PLAYER_NAME];
    format(charName, sizeof(charName), "%s", gChar[playerid][slot][ch_name]);

    new Float:w = GetPlayerInvWeight(playerid);
    new weightStr[32];
    format(weightStr, sizeof(weightStr), "%.2f / %.2f", w, MAX_INV_WEIGHT);

    // Build JSON langsung ke gTmpInvData[playerid] — per-player buffer, aman
    new jsonPlayer[1024], jsonGround[512];
    BuildInventoryJSON(playerid, jsonPlayer, sizeof(jsonPlayer));

    new Float:px, Float:py, Float:pz;
    GetPlayerPos(playerid, px, py, pz);

    new groundTitle[32] = "Ground";
    new groundWeight[32] = "0.00";

    new gi = FindNearestGroundItem(playerid, px, py, pz);
    gViewingGround[playerid] = gi;

    if(gi != -1) {
        new idx = GetItemIndex(gGroundItems[gi][gi_itemId]);
        new Float:gw = idx != -1 ? gItems[idx][itm_weight] * float(gGroundItems[gi][gi_count]) : 0.0;
        format(groundWeight, sizeof(groundWeight), "%.2f", gw);

        new itemId = 0, itemName[64] = "Item", itemIcon[64] = "default";
        if(idx != -1) {
            itemId = gItems[idx][itm_id];
            format(itemName, sizeof(itemName), "%s", gItems[idx][itm_name]);
            format(itemIcon, sizeof(itemIcon), "%s", gItems[idx][itm_icon]);
        }
        format(jsonGround, sizeof(jsonGround),
            "[{\"slot\":1,\"id\":%d,\"name\":\"%s\",\"icon\":\"%s\",\"count\":%d,\"weight\":%.2f}]",
            itemId, itemName, itemIcon,
            gGroundItems[gi][gi_count], gw);
    } else {
        format(jsonGround, sizeof(jsonGround), "[]");
    }

    // Simpan ke per-player buffer
    format(gTmpInvData[playerid], 2048, "%s|%s|%s|%s|%s|%s",
        charName, weightStr, jsonPlayer, groundTitle, groundWeight, jsonGround);

    printf("[INV] OpenInventory: data built for %d: %s", playerid, gTmpInvData[playerid]);

    gInvOpen[playerid]  = true;
    gInvReady[playerid] = false;

    new final_url[128];
    format(final_url, sizeof(final_url), "%s?v=%d", INV_BROWSER_URL, random(99999));
    cef_create_browser(playerid, INV_BROWSER_ID, final_url, true, true);

    printf("[INV] cef_create_browser called for player %d", playerid);
}

public OnInvReady(playerid, params[])
{
    printf("[INV] OnInvReady called for player %d, invOpen=%d", playerid, gInvOpen[playerid]);

    if(!gInvOpen[playerid]) {
        printf("[INV] WARNING: inv:ready received but gInvOpen is false for player %d", playerid);
        return;
    }

    gInvReady[playerid] = true;

    // Delay 300ms — biar cef.on('inv:open') di JS sudah keregister
    SetPreciseTimer("SendInvData", 300, false, "d", playerid);
}

public SendInvData(playerid)
{
    printf("[INV] SendInvData: player=%d open=%d ready=%d", playerid, gInvOpen[playerid], gInvReady[playerid]);
    if(!gInvOpen[playerid] || !gInvReady[playerid]) return;

    new slot = gActiveSlot[playerid];
    new charName[MAX_PLAYER_NAME];
    format(charName, sizeof(charName), "%s", gChar[playerid][slot][ch_name]);

    new Float:w = GetPlayerInvWeight(playerid);
    new weightStr[32];
    format(weightStr, sizeof(weightStr), "%.2f / %.2f", w, MAX_INV_WEIGHT);

    new jsonPlayer[1024];
    BuildInventoryJSON(playerid, jsonPlayer, sizeof(jsonPlayer));

    new Float:px, Float:py, Float:pz;
    GetPlayerPos(playerid, px, py, pz);
    new gi = gViewingGround[playerid];
    new groundTitle[32] = "Ground";
    new groundWeight[32] = "0.00";
    new jsonGround[512] = "[]";

    if(gi != -1 && gGroundItems[gi][gi_active]) {
        new idx = GetItemIndex(gGroundItems[gi][gi_itemId]);
        new Float:gw = idx != -1 ? gItems[idx][itm_weight] * float(gGroundItems[gi][gi_count]) : 0.0;
        format(groundWeight, sizeof(groundWeight), "%.2f", gw);
        new itemId = 0, itemName[64] = "Item", itemIcon[64] = "default";
        if(idx != -1) {
            itemId = gItems[idx][itm_id];
            format(itemName, sizeof(itemName), "%s", gItems[idx][itm_name]);
            format(itemIcon, sizeof(itemIcon), "%s", gItems[idx][itm_icon]);
        }
        format(jsonGround, sizeof(jsonGround),
            "[{\"slot\":1,\"id\":%d,\"name\":\"%s\",\"icon\":\"%s\",\"count\":%d,\"weight\":%.2f}]",
            itemId, itemName, itemIcon, gGroundItems[gi][gi_count], gw);
    }

    // Kirim sebagai JSON object — hindari masalah encoding CEFSTR pipe
    new eventJson[2200];
    format(eventJson, sizeof(eventJson),
        "{\"n\":\"%s\",\"w\":\"%s\",\"p\":%s,\"gt\":\"%s\",\"gw\":\"%s\",\"g\":%s}",
        charName, weightStr, jsonPlayer, groundTitle, groundWeight, jsonGround);

    printf("[INV] Emitting JSON: %s", eventJson);
    cef_emit_event(playerid, "inv:open", CEFSTR(eventJson));
}


stock CloseInventory(playerid)
{
    if(!gInvOpen[playerid]) return;
    gInvOpen[playerid] = false;
    gInvReady[playerid] = false;
    gViewingGround[playerid] = -1;
    cef_hide_browser(playerid, INV_BROWSER_ID, true);
    cef_focus_browser(playerid, INV_BROWSER_ID, false);
}

// ---------- drop item ----------
forward OnGroundItemDropped(playerid, groundSlot);

stock DropItem(playerid, invSlot, count)
{
    if(gPlayerItems[playerid][invSlot][pi_itemId] == 0) return;
    if(count <= 0 || count > gPlayerItems[playerid][invSlot][pi_count]) return;

    new gi = GetFreeGroundSlot();
    if(gi == -1) { SendClientMessage(playerid, 0xFF4444FF, "[INV] Ground penuh."); return; }

    new Float:px, Float:py, Float:pz;
    GetPlayerPos(playerid, px, py, pz);

    gGroundItems[gi][gi_active]   = true;
    gGroundItems[gi][gi_itemId]   = gPlayerItems[playerid][invSlot][pi_itemId];
    gGroundItems[gi][gi_count]    = count;
    gGroundItems[gi][gi_posX]     = px;
    gGroundItems[gi][gi_posY]     = py;
    gGroundItems[gi][gi_posZ]     = pz;
    gGroundItems[gi][gi_world]    = GetPlayerVirtualWorld(playerid);
    gGroundItems[gi][gi_interior] = GetPlayerInterior(playerid);
    gGroundItems[gi][gi_id]       = 0;

    // Kurangi dari inventory
    gPlayerItems[playerid][invSlot][pi_count] -= count;
    if(gPlayerItems[playerid][invSlot][pi_count] <= 0) {
        gPlayerItems[playerid][invSlot][pi_itemId] = 0;
        gPlayerItems[playerid][invSlot][pi_count]  = 0;
    }
    SavePlayerSlot(playerid, invSlot);

    // Spawn object & label
    SpawnGroundObject(gi);

    // Save ke DB
    new q[256];
    mysql_format(g_db, q, sizeof(q),
        "INSERT INTO ground_items (item_id,count,posX,posY,posZ,world,interior) VALUES (%d,%d,%.4f,%.4f,%.4f,%d,%d)",
        gGroundItems[gi][gi_itemId], gGroundItems[gi][gi_count],
        px, py, pz,
        gGroundItems[gi][gi_world], gGroundItems[gi][gi_interior]);
    mysql_pquery(g_db, q, "OnGroundItemDropped", "dd", playerid, gi);
}

public OnGroundItemDropped(playerid, groundSlot)
{
    gGroundItems[groundSlot][gi_id] = cache_insert_id();
}

// ---------- pickup item ----------
stock PickupItem(playerid, gi)
{
    if(!gGroundItems[gi][gi_active]) return;

    new Float:px, Float:py, Float:pz;
    GetPlayerPos(playerid, px, py, pz);
    new Float:dist = floatsqroot(
        floatpower(px - gGroundItems[gi][gi_posX], 2.0) +
        floatpower(py - gGroundItems[gi][gi_posY], 2.0));
    if(dist > PICKUP_DISTANCE) {
        SendClientMessage(playerid, 0xFF4444FF, "[INV] Terlalu jauh untuk mengambil item."); return;
    }

    // Cek weight
    new idx = GetItemIndex(gGroundItems[gi][gi_itemId]);
    if(idx == -1) return;
    new Float:addWeight = gItems[idx][itm_weight] * float(gGroundItems[gi][gi_count]);
    if(GetPlayerInvWeight(playerid) + addWeight > MAX_INV_WEIGHT) {
        SendClientMessage(playerid, 0xFF4444FF, "[INV] Berat inventory melebihi batas 50kg."); return;
    }

    // Cek slot
    new freeSlot = GetFreeSlot(playerid);
    if(freeSlot == -1) {
        SendClientMessage(playerid, 0xFF4444FF, "[INV] Inventory penuh. Buang item dulu."); return;
    }

    // Cek apakah ada slot sama item yang belum penuh (stack)
    new stackSlot = -1;
    for(new s = 0; s < MAX_INV_SLOTS; s++) {
        if(gPlayerItems[playerid][s][pi_itemId] == gGroundItems[gi][gi_itemId]) {
            if(gPlayerItems[playerid][s][pi_count] < gItems[idx][itm_maxStack]) {
                stackSlot = s; break;
            }
        }
    }

    new targetSlot = (stackSlot != -1) ? stackSlot : freeSlot;
    gPlayerItems[playerid][targetSlot][pi_itemId] = gGroundItems[gi][gi_itemId];
    gPlayerItems[playerid][targetSlot][pi_count] += gGroundItems[gi][gi_count];
    if(gPlayerItems[playerid][targetSlot][pi_count] > gItems[idx][itm_maxStack])
        gPlayerItems[playerid][targetSlot][pi_count] = gItems[idx][itm_maxStack];

    SavePlayerSlot(playerid, targetSlot);
    DestroyGroundItem(gi);

    gViewingGround[playerid] = -1;
}

// ---------- give item ----------
stock GiveItem(senderid, targetid, invSlot, count)
{
    if(!IsPlayerConnected(targetid) || targetid == senderid) return;

    new Float:sx, Float:sy, Float:sz, Float:tx, Float:ty, Float:tz;
    GetPlayerPos(senderid, sx, sy, sz);
    GetPlayerPos(targetid, tx, ty, tz);
    new Float:dist = floatsqroot(
        floatpower(sx-tx,2.0) + floatpower(sy-ty,2.0));
    if(dist > GIVE_DISTANCE) {
        SendClientMessage(senderid, 0xFF4444FF, "[INV] Player terlalu jauh."); return;
    }

    if(gPlayerItems[senderid][invSlot][pi_itemId] == 0) return;
    if(count <= 0 || count > gPlayerItems[senderid][invSlot][pi_count]) return;

    new idx = GetItemIndex(gPlayerItems[senderid][invSlot][pi_itemId]);
    if(idx == -1) return;

    new Float:addW = gItems[idx][itm_weight] * float(count);
    if(GetPlayerInvWeight(targetid) + addW > MAX_INV_WEIGHT) {
        SendClientMessage(senderid, 0xFF4444FF, "[INV] Inventory target terlalu berat."); return;
    }
    new freeSlot = GetFreeSlot(targetid);
    if(freeSlot == -1) {
        SendClientMessage(senderid, 0xFF4444FF, "[INV] Inventory target penuh."); return;
    }

    // Transfer
    gPlayerItems[senderid][invSlot][pi_count] -= count;
    if(gPlayerItems[senderid][invSlot][pi_count] <= 0) {
        gPlayerItems[senderid][invSlot][pi_itemId] = 0;
        gPlayerItems[senderid][invSlot][pi_count]  = 0;
    }
    SavePlayerSlot(senderid, invSlot);

    // cek stack di target
    new stackSlot = -1;
    for(new s = 0; s < MAX_INV_SLOTS; s++) {
        if(gPlayerItems[targetid][s][pi_itemId] == gPlayerItems[senderid][invSlot][pi_itemId]) {
            if(gPlayerItems[targetid][s][pi_count] < gItems[idx][itm_maxStack]) {
                stackSlot = s; break;
            }
        }
    }
    new tSlot = (stackSlot != -1) ? stackSlot : freeSlot;
    gPlayerItems[targetid][tSlot][pi_itemId]  = gItems[idx][itm_id];
    gPlayerItems[targetid][tSlot][pi_count]  += count;
    SavePlayerSlot(targetid, tSlot);

    new msg[128];
    format(msg, sizeof(msg), "[INV] Kamu memberi %dx %s ke %s.",
        count, gItems[idx][itm_name], gChar[targetid][gActiveSlot[targetid]][ch_name]);
    SendClientMessage(senderid, 0x00FF00FF, msg);
    format(msg, sizeof(msg), "[INV] Kamu menerima %dx %s dari %s.",
        count, gItems[idx][itm_name], gChar[senderid][gActiveSlot[senderid]][ch_name]);
    SendClientMessage(targetid, 0x00FF00FF, msg);
}

// ---------- use item ----------
stock UseItem(playerid, invSlot)
{
    if(gPlayerItems[playerid][invSlot][pi_itemId] == 0) return;
    new idx = GetItemIndex(gPlayerItems[playerid][invSlot][pi_itemId]);
    if(idx == -1 || !gItems[idx][itm_usable]) {
        SendClientMessage(playerid, 0xFF4444FF, "[INV] Item ini tidak bisa dipakai."); return;
    }

    new effect[32];
    format(effect, sizeof(effect), "%s", gItems[idx][itm_effect]);

    if(strcmp(effect, "health", true) == 0) {
        new Float:hp; GetPlayerHealth(playerid, hp);
        new Float:newHp = hp + 50.0;
        if(newHp > 100.0) newHp = 100.0;
        SetPlayerHealth(playerid, newHp);
        SendClientMessage(playerid, 0x00FF00FF, "[INV] HP kamu bertambah.");
    } else if(strcmp(effect, "hungry", true) == 0) {
        new slot = gActiveSlot[playerid];
        gChar[playerid][slot][ch_hungry] = min(gChar[playerid][slot][ch_hungry] + 30, 100);
        SendClientMessage(playerid, 0x00FF00FF, "[INV] Lapar kamu berkurang.");
    } else if(strcmp(effect, "thirst", true) == 0) {
        new slot = gActiveSlot[playerid];
        gChar[playerid][slot][ch_thirst] = min(gChar[playerid][slot][ch_thirst] + 30, 100);
        SendClientMessage(playerid, 0x00FF00FF, "[INV] Haus kamu berkurang.");
    } else if(strcmp(effect, "stress", true) == 0) {
        new slot = gActiveSlot[playerid];
        gChar[playerid][slot][ch_stress] = max(gChar[playerid][slot][ch_stress] - 20, 0);
        SendClientMessage(playerid, 0x00FF00FF, "[INV] Stres kamu berkurang.");
    }

    // kurangi item
    gPlayerItems[playerid][invSlot][pi_count]--;
    if(gPlayerItems[playerid][invSlot][pi_count] <= 0) {
        gPlayerItems[playerid][invSlot][pi_itemId] = 0;
        gPlayerItems[playerid][invSlot][pi_count]  = 0;
    }
    SavePlayerSlot(playerid, invSlot);
    UpdateInventoryCEF(playerid);
}

// ---------- CEF action handler ----------
public CEFInventoryAction(playerid, params[])
{
    // format dari JS: "action|fromGrid|slot|count|extra"
    // action: drop, pickup, give, use
    new action[16], fromGrid[12], slotStr[4], countStr[6], extra[32];
    new i = 0, j = 0, part = 0, len = strlen(params);
    new tmp[128];
    while(i <= len && part < 5) {
        if(params[i] == '|' || params[i] == '\0') {
            tmp[j] = '\0';
            switch(part) {
                case 0: format(action,   sizeof(action),   "%s", tmp);
                case 1: format(fromGrid, sizeof(fromGrid), "%s", tmp);
                case 2: format(slotStr,  sizeof(slotStr),  "%s", tmp);
                case 3: format(countStr, sizeof(countStr), "%s", tmp);
                case 4: format(extra,    sizeof(extra),    "%s", tmp);
            }
            part++; j = 0;
        } else { tmp[j++] = params[i]; }
        i++;
    }

    new invSlot = strval(slotStr) - 1; // JS kirim 1-based
    new count   = strval(countStr);
    if(count < 1) count = 1;

    if(strcmp(action, "drop", true) == 0) {
        DropItem(playerid, invSlot, count);
        UpdateInventoryCEF(playerid);
    } else if(strcmp(action, "pickup", true) == 0) {
        new gi = gViewingGround[playerid];
        if(gi != -1) PickupItem(playerid, gi);
        UpdateInventoryCEF(playerid);
    } else if(strcmp(action, "give", true) == 0) {
        new targetid = strval(extra);
        GiveItem(playerid, targetid, invSlot, count);
        UpdateInventoryCEF(playerid);
    } else if(strcmp(action, "use", true) == 0) {
        UseItem(playerid, invSlot);
    } else if(strcmp(action, "close", true) == 0) {
        CloseInventory(playerid);
    }
}

stock UpdateInventoryCEF(playerid)
{
    if(!gInvOpen[playerid] || !gInvReady[playerid]) return;

    new slot = gActiveSlot[playerid];
    new charName[MAX_PLAYER_NAME];
    format(charName, sizeof(charName), "%s", gChar[playerid][slot][ch_name]);

    new Float:w = GetPlayerInvWeight(playerid);
    new weightStr[32];
    format(weightStr, sizeof(weightStr), "%.2f / %.2f", w, MAX_INV_WEIGHT);

    new jsonPlayer[1024];
    BuildInventoryJSON(playerid, jsonPlayer, sizeof(jsonPlayer));

    new gi = gViewingGround[playerid];
    new groundWeight[32] = "0.00";
    new jsonGround[512] = "[]";

    if(gi != -1 && gGroundItems[gi][gi_active]) {
        new idx = GetItemIndex(gGroundItems[gi][gi_itemId]);
        new Float:gw = idx != -1 ? gItems[idx][itm_weight] * float(gGroundItems[gi][gi_count]) : 0.0;
        format(groundWeight, sizeof(groundWeight), "%.2f", gw);
        new itemId = 0, itemName[64] = "Item", itemIcon[64] = "default";
        if(idx != -1) {
            itemId = gItems[idx][itm_id];
            format(itemName, sizeof(itemName), "%s", gItems[idx][itm_name]);
            format(itemIcon, sizeof(itemIcon), "%s", gItems[idx][itm_icon]);
        }
        format(jsonGround, sizeof(jsonGround),
            "[{\"slot\":1,\"id\":%d,\"name\":\"%s\",\"icon\":\"%s\",\"count\":%d,\"weight\":%.2f}]",
            itemId, itemName, itemIcon, gGroundItems[gi][gi_count], gw);
    }

    new eventJson[2200];
    format(eventJson, sizeof(eventJson),
        "{\"n\":\"%s\",\"w\":\"%s\",\"p\":%s,\"gt\":\"Ground\",\"gw\":\"%s\",\"g\":%s}",
        charName, weightStr, jsonPlayer, groundWeight, jsonGround);

    cef_emit_event(playerid, "inv:update", CEFSTR(eventJson));
}

// ---------- cari ground item terdekat ----------
stock FindNearestGroundItem(playerid, Float:px, Float:py, Float:pz)
{
    new best = -1;
    new Float:bestDist = PICKUP_DISTANCE;
    new world = GetPlayerVirtualWorld(playerid);
    new interior = GetPlayerInterior(playerid);
    for(new i = 0; i < MAX_GROUND_ITEMS; i++) {
        if(!gGroundItems[i][gi_active]) continue;
        if(gGroundItems[i][gi_world] != world) continue;
        if(gGroundItems[i][gi_interior] != interior) continue;
        new Float:d = floatsqroot(
            floatpower(px - gGroundItems[i][gi_posX], 2.0) +
            floatpower(py - gGroundItems[i][gi_posY], 2.0));
        if(d < bestDist) { bestDist = d; best = i; }
    }
    return best;
}