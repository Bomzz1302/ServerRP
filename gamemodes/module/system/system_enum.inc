enum E_ACCOUNT {
    acc_id,
    acc_ucpName[MAX_PLAYER_NAME],
    bool:acc_loggedIn
}

enum E_CHARACTER {
    ch_id,
    ch_slot,
    ch_name[MAX_PLAYER_NAME],
    ch_dob[12],
    ch_skin,
    Float:ch_health,
    Float:ch_armour,
    Float:ch_posX,
    Float:ch_posY,
    Float:ch_posZ,
    Float:ch_angle,
    ch_interior,
    ch_vworld,
    ch_level,
    ch_money,
    ch_kills,
    ch_deaths,
    ch_hungry,
    ch_thirst,
    ch_stamina,
    ch_stress,
    ch_admin,
    bool:ch_loaded
}

enum E_ITEM {
    itm_id,
    itm_name[64],
    itm_icon[64],
    Float:itm_weight,
    itm_maxStack,
    bool:itm_usable,
    itm_effect[32]
}

enum E_PLAYER_ITEM {
    pi_id,
    pi_itemId,
    pi_slot,
    pi_count
}

enum E_GROUND_ITEM {
    gi_id,
    gi_itemId,
    gi_count,
    Float:gi_posX,
    Float:gi_posY,
    Float:gi_posZ,
    gi_world,
    gi_interior,
    gi_objectId,    // CreateObject return value
    gi_labelId,     // Create3DTextLabel return value
    bool:gi_active
}