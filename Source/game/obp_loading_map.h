/* Map identifiers from the installed OBP arena metadata.
 * Display names reuse the existing OBP_NAMES_MAP_* StringEd references.
 * English is retained only as a safe fallback, not as the primary text. */
#ifndef OBP_LOADING_MAP_H
#define OBP_LOADING_MAP_H

typedef struct {
    const char *map;
    const char *ref;
    const char *english;
} obpLoadingMap_t;

static const obpLoadingMap_t obpLoadingMaps[] = {
    {"academy1", "OBP_NAMES_MAP_D746AE66", "Yavin 4 Academy"},
    {"artus_detention", "OBP_NAMES_MAP_F1E27D7A", "Artus Detention"},
    {"artus_mine", "OBP_NAMES_MAP_EA4F8ECD", "Artus Mine"},
    {"artus_topside", "OBP_NAMES_MAP_C8B1C4F2", "Artus Topside"},
    {"bespin_platform", "OBP_NAMES_MAP_DBD47B73", "Bespin Platform"},
    {"bespin_streets", "OBP_NAMES_MAP_68A8B67C", "Bespin Streets"},
    {"bespin_undercity", "OBP_NAMES_MAP_924E8819", "Bespin Undercity"},
    {"cairn_assembly", "OBP_NAMES_MAP_072840DC", "Cairn Assembly"},
    {"cairn_bay", "OBP_NAMES_MAP_91A7318C", "Cairn Bay"},
    {"cairn_dock1", "OBP_NAMES_MAP_2DBE412C", "Cairn Dock 1"},
    {"cairn_reactor", "OBP_NAMES_MAP_C8E5F9AE", "Cairn Reactor"},
    {"ctf_bespin", "OBP_NAMES_MAP_D23E276F", "Bespin Exhaust Shafts"},
    {"ctf_imperial", "OBP_NAMES_MAP_44C40275", "Bespin Garrison 27-D"},
    {"ctf_ns_streets", "OBP_NAMES_MAP_9EB377E3", "Nar Shaddaa Warring Factions"},
    {"ctf_yavin", "OBP_NAMES_MAP_4D29A26C", "Yavin 4 Temple Tournament"},
    {"doom_comm", "OBP_NAMES_MAP_24C85726", "Doomgiver Communications"},
    {"doom_detention", "OBP_NAMES_MAP_49693265", "Doomgiver Detention"},
    {"doom_shields", "OBP_NAMES_MAP_BC76F217", "Doomgiver Shields"},
    {"duel_bay", "OBP_NAMES_MAP_2D8A848A", "Death Star Shuttle Bay"},
    {"duel_bespin", "OBP_NAMES_MAP_EDAC964D", "Bespin Air Vanes"},
    {"duel_carbon", "OBP_NAMES_MAP_090FFF7B", "Bespin Carbon Chamber"},
    {"duel_hangar", "OBP_NAMES_MAP_B30A5CD3", "Imperial 1 Star Destroyer Hangar Bay"},
    {"duel_jedi", "OBP_NAMES_MAP_704BEAEA", "Zonju V Battleground Jedi 2.0"},
    {"duel_pit", "OBP_NAMES_MAP_18E38072", "Death Star Trial Pit"},
    {"duel_training", "OBP_NAMES_MAP_C7AB5437", "Korriban Training"},
    {"ffa_bespin", "OBP_NAMES_MAP_68A8B67C", "Bespin Streets"},
    {"ffa_deathstar", "OBP_NAMES_MAP_6E6383FB", "Death Star"},
    {"ffa_imperial", "OBP_NAMES_MAP_9624C6A0", "Imperial 1 Star Destroyer"},
    {"ffa_ns_hideout", "OBP_NAMES_MAP_F0F39536", "Nar Shaddaa Garbage Facility"},
    {"ffa_ns_streets", "OBP_NAMES_MAP_40BCEAFE", "Nar Shaddaa Streets"},
    {"ffa_raven", "OBP_NAMES_MAP_9150630E", "Empire Laboratories"},
    {"ffa_yavin", "OBP_NAMES_MAP_3CA9C8B5", "Yavin 4 Massassi Temple"},
    {"hoth2", "OBP_NAMES_MAP_D30050C7", "Hoth Finding the Base"},
    {"hoth3", "OBP_NAMES_MAP_6A5CBDCA", "Hoth Echo Base"},
    {"kejim_base", "OBP_NAMES_MAP_C963AC0C", "Kejim Base"},
    {"kejim_post", "OBP_NAMES_MAP_0EE85933", "Kejim Post"},
    {"kor1", "OBP_NAMES_MAP_DED58D6A", "Korriban Sith Catacombs"},
    {"kor2", "OBP_NAMES_MAP_1274C326", "Korriban Tomb of Ragnos"},
    {"mp/ctf1", "OBP_NAMES_MAP_5F36A6AE", "Death Star Drop Zone"},
    {"mp/ctf2", "OBP_NAMES_MAP_1F99E5D7", "Hoth Wasteland"},
    {"mp/ctf3", "OBP_NAMES_MAP_20329837", "Yavin 4 Hilltops"},
    {"mp/ctf4", "OBP_NAMES_MAP_60CDDB21", "Coruscant Streets"},
    {"mp/ctf5", "OBP_NAMES_MAP_0E1C91D8", "Byss Factory"},
    {"mp/ctf_bonus1", "OBP_NAMES_MAP_5A66B9D4", "Chandrila Rift of Shadows"},
    {"mp/duel1", "OBP_NAMES_MAP_2F37EE63", "Bespin Courtyard"},
    {"mp/duel10", "OBP_NAMES_MAP_56F13105", "Vjun Fuel Processing"},
    {"mp/duel2", "OBP_NAMES_MAP_EA9EFC51", "Death Star Generator Room"},
    {"mp/duel3", "OBP_NAMES_MAP_A7A67223", "Death Star Shaft"},
    {"mp/duel4", "OBP_NAMES_MAP_714EEED5", "Death Star Control Room"},
    {"mp/duel5", "OBP_NAMES_MAP_087908C9", "Taspir Landing"},
    {"mp/duel6", "OBP_NAMES_MAP_204D386B", "Yavin 4 Training Area"},
    {"mp/duel7", "OBP_NAMES_MAP_CE8F3B78", "Tatooine Rancor Pit"},
    {"mp/duel8", "OBP_NAMES_MAP_9582A662", "Korriban Abandoned City"},
    {"mp/duel9", "OBP_NAMES_MAP_D4628C30", "Hoth Canyon"},
    {"mp/duel_bonus1", "OBP_NAMES_MAP_60CDDB21", "Coruscant Streets"},
    {"mp/ffa1", "OBP_NAMES_MAP_B82332DE", "Vjun Sentinel"},
    {"mp/ffa2", "OBP_NAMES_MAP_ADDE4308", "Korriban Tombs"},
    {"mp/ffa3", "OBP_NAMES_MAP_F39A76E1", "Tatooine City"},
    {"mp/ffa4", "OBP_NAMES_MAP_E23EC4EA", "Chandrila Rift Sanctuary"},
    {"mp/ffa5", "OBP_NAMES_MAP_23213053", "Taspir Base"},
    {"mp/ffa_bonus1", "OBP_NAMES_MAP_C43E6F04", "Bespin Gas Mine"},
    {"mp/ffa_bonus2", "OBP_NAMES_MAP_977679C3", "Yavin 4 The Fortress"},
    {"mp/ffa_bonus3", "OBP_NAMES_MAP_3F26C294", "Byss Conquest"},
    {"mp/ffa_bonus4", "OBP_NAMES_MAP_0A12D9B5", "Ord Mantell Canyon"},
    {"mp/siege_desert", "OBP_NAMES_MAP_CA3EAD8C", "Tatooine Desert Rescue"},
    {"mp/siege_destroyer", "OBP_NAMES_MAP_09F07B4F", "Imperial 1 Star Destroyer Assault"},
    {"mp/siege_hoth", "OBP_NAMES_MAP_3203C8F8", "Hoth Attack"},
    {"mp/siege_korriban", "OBP_NAMES_MAP_A36FFB82", "Korriban Valley"},
    {"ns_hideout", "OBP_NAMES_MAP_3A70088E", "Nar Shaddaa Hideout"},
    {"ns_starpad", "OBP_NAMES_MAP_33990813", "Nar Shaddaa Starpad"},
    {"ns_streets", "OBP_NAMES_MAP_40BCEAFE", "Nar Shaddaa Streets"},
    {"t1_danger", "OBP_NAMES_MAP_9953601D", "Blenjeel Merchant Rescue"},
    {"t1_fatal", "OBP_NAMES_MAP_A4E05A60", "Bakura Emergency Assistance"},
    {"t1_inter", "OBP_NAMES_MAP_0342E87C", "Yavin 4 Cutscene"},
    {"t1_rail", "OBP_NAMES_MAP_E0DFB6CA", "Corellia Cult Investigation"},
    {"t1_sour", "OBP_NAMES_MAP_4AA2F14B", "Tatooine Mercenary Activity"},
    {"t1_surprise", "OBP_NAMES_MAP_10DA485B", "Tatooine Droid Recovery"},
    {"t2_cot", "OBP_NAMES_MAP_7646D343", "Tatooine Crash Investigation"},
    {"t2_dpred", "OBP_NAMES_MAP_C6C94BCB", "Dosuun Cult Investigation"},
    {"t2_port", "OBP_NAMES_MAP_6189B85C", "Okofo Capture Remnant Officer"},
    {"t2_rancor", "OBP_NAMES_MAP_D0FB41C9", "Nar Kreeta Rescue Mission"},
    {"t2_rogue", "OBP_NAMES_MAP_5A6E2914", "Coruscant Capture Crime Lord"},
    {"t2_trip", "OBP_NAMES_MAP_222EEB3A", "Zonju V Meet Contact"},
    {"t2_wedge", "OBP_NAMES_MAP_BE6C3069", "Kril'dor Covert operation"},
    {"t3_bounty", "OBP_NAMES_MAP_A5D6CB91", "Ord Mantell Weapon Destruction"},
    {"t3_byss", "OBP_NAMES_MAP_96F450E2", "Byss Force Theft Investigation"},
    {"t3_hevil", "OBP_NAMES_MAP_CA6A1A98", "Yalara Dismantle Device"},
    {"t3_rift", "OBP_NAMES_MAP_F76DA0A2", "Chandrila Cult Sighting"},
    {"t3_stamp", "OBP_NAMES_MAP_85204202", "Tanaab Cult Investigation"},
    {"taspir1", "OBP_NAMES_MAP_D98BA458", "Taspir Outside Cult facility"},
    {"taspir2", "OBP_NAMES_MAP_C5110707", "Taspir Inside Cult Facility"},
    {"vjun1", "OBP_NAMES_MAP_8C52E0DB", "Vjun Outside Bast Castle"},
    {"vjun2", "OBP_NAMES_MAP_0E83E580", "Vjun Bast Castle Underworks"},
    {"vjun3", "OBP_NAMES_MAP_F07C03D8", "Vjun Bast Castle"},
    {"yavin1b", "OBP_NAMES_MAP_A0BE69E5", "Yavin 4 Forest"},
    {"yavin2", "OBP_NAMES_MAP_704669FA", "Yavin 4 Training"},
    {"yavin_canyon", "OBP_NAMES_MAP_83E947C0", "Yavin 4 Canyon"},
    {"yavin_courtyard", "OBP_NAMES_MAP_15391E3F", "Yavin 4 Courtyard"},
    {"yavin_final", "OBP_NAMES_MAP_FFCE84E4", "Yavin 4 Final"},
    {"yavin_swamp", "OBP_NAMES_MAP_4BD7A580", "Yavin 4 Swamp"},
    {"yavin_temple", "OBP_NAMES_MAP_F0CA1925", "Yavin 4 Temple"},
    {"yavin_trial", "OBP_NAMES_MAP_830B41A0", "Yavin 4 Trial"},
};

/* The serverinfo key is normally the short BSP path (including mp/ where relevant). */
static const char *OBP_LoadingMapName(const char *map, const char *message)
{
    static char fallback[MAX_QPATH];
    char id[MAX_QPATH];
    char *p;
    const char *base;
    unsigned int i;
    qboolean wordStart = qtrue;
    if (!map || !*map) return OBP_LocalText("OBP_LOADING_UNKNOWN_MAP", "Unknown map");
    if (!Q_stricmpn(map, "maps/", 5)) map += 5;
    Q_strncpyz(id, map, sizeof(id));
    p = strrchr(id, '.');
    if (p && !Q_stricmp(p, ".bsp")) *p = 0;
    for (i = 0; i < sizeof(obpLoadingMaps) / sizeof(obpLoadingMaps[0]); ++i)
        if (!Q_stricmp(id, obpLoadingMaps[i].map))
            return OBP_LocalText(obpLoadingMaps[i].ref, obpLoadingMaps[i].english);
    if (message && *message) {
        const char *localized = OBP_LocalName("MAP", message);
        if (localized && localized[0] && localized[0] != '@') return localized;
    }
    /* Uncatalogued third-party map: strip the path and extension, not the map ID itself. */
    base = strrchr(id, '/');
    Q_strncpyz(fallback, base ? base + 1 : id, sizeof(fallback));
    for (p = fallback; *p; ++p) {
        if (*p == '_' || *p == '-') { *p = ' '; wordStart = qtrue; }
        else if (*p == ' ') wordStart = qtrue;
        else {
            if (wordStart && *p >= 'a' && *p <= 'z') *p -= 'a' - 'A';
            wordStart = qfalse;
        }
    }
    return fallback;
}
#endif
