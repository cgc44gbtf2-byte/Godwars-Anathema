/* The Fae class through the real command table: joining, training, forms,
 * attacks, resistance, travel, equipment, bloodpact and the channel. */
#define main aura_fixture_main
#include "test_hybrid_aura.c"
#undef main

static void fae_run(CHAR_DATA *ch, const char *line)
{
    char buf[MAX_INPUT_LENGTH];
    snprintf(buf, sizeof buf, "%s", line);
    ch->wait = 0;
    interpret(ch, buf);
}

static void quiet(void)
{
    for (int n = 0; n < 3; n++) { descs[n].outtop = 0; outputs[n][0] = '\0'; }
}

static void setup_court(long attack, long defence, long court)
{
    fixture(CLASS_NONE, 0, 0, -1, 0);
    actors[0].clan = str_dup("");
    fae_initialize(&actors[0], court);
    pcs[0].powers[FAE_ATTACK] = attack;
    pcs[0].powers[FAE_DEFENCE] = defence;
    for (int n = 0; n < 3; n++)
    {
	pcs[n].flag = FLAG_PK;
	actors[n].save_attempt_time = current_time;
	for (int k = 0; k < 5; k++) actors[n].stats[k] = 5;
	actors[n].morph = str_dup("");   /* trueform frees and replaces it */
    }
    actors[0].primal = 100000; pcs[0].quest = 50000;
}

static void setup(long attack, long defence)
{
    setup_court(attack, defence, FAE_CLAN_NONE);
}

static void joining(void)
{
    /* autoclass fae, with the stat floor. */
    fixture(CLASS_NONE, 0, 0, -1, 0);
    for (int k = 0; k < 5; k++) actors[0].stats[k] = 1;
    fae_run(&actors[0], "autoclass fae");
    assert(actors[0].class == CLASS_NONE && strstr(outputs[0], "requirements"));
    for (int k = 0; k < 5; k++) actors[0].stats[k] = 5;
    actors[0].clan = str_dup("");
    quiet(); fae_run(&actors[0], "autoclass fae");          /* a court is required */
    assert(actors[0].class == CLASS_NONE && strstr(outputs[0], "Fire, Ice, Lightning"));
    quiet(); fae_run(&actors[0], "autoclass fae frost");
    assert(actors[0].class == CLASS_NONE);
    quiet(); fae_run(&actors[0], "autoclass fae ice");
    assert(actors[0].class == CLASS_FAE && IS_FAE(&actors[0]));
    assert(fae_clan(&actors[0]) == FAE_CLAN_ICE && !strcmp(actors[0].clan, "Ice Court"));

    /* Bloodpact: an offer, then the recruit's own acceptance. */
    setup_court(9, 9, FAE_CLAN_LIGHTNING);
    actors[1].class = CLASS_NONE; actors[1].clan = str_dup("");
    long primal = actors[0].primal;
    fae_run(&actors[0], "bloodpact beta");
    assert(actors[1].class == CLASS_NONE && strstr(outputs[1], "bloodpact accept"));
    fae_run(&actors[2], "bloodpact accept alpha");          /* not offered */
    assert(actors[2].class == CLASS_NONE && strstr(outputs[2], "not offered"));
    fae_run(&actors[1], "bloodpact accept alpha");
    assert(actors[1].class == CLASS_FAE && actors[0].primal == primal - 100);
    /* The recruit joins the Fae's court. */
    assert(fae_clan(&actors[1]) == FAE_CLAN_LIGHTNING && !strcmp(actors[1].clan, "Lightning Court"));
    quiet(); fae_run(&actors[1], "bloodpact accept alpha");  /* used up */
    assert(strstr(outputs[1], "not offered"));

    /* Too weak, already classed and staff targets are refused. */
    setup(8, 9); actors[1].class = CLASS_NONE;
    fae_run(&actors[0], "bloodpact beta");
    assert(strstr(outputs[0], "Attack 9 and Defence 9"));
    setup(9, 9); actors[1].class = CLASS_MONK;
    fae_run(&actors[0], "bloodpact beta");
    assert(strstr(outputs[0], "another path"));
    setup(9, 9); actors[1].class = CLASS_NONE; actors[1].level = LEV_BUI;
    fae_run(&actors[0], "bloodpact beta");
    assert(strstr(outputs[0], "Not on staff"));
}

static void training(void)
{
    setup(0, 0);
    fae_run(&actors[0], "faepower");
    assert(strstr(outputs[0], "Elemental Attack 0/10"));
    long primal = actors[0].primal;
    fae_run(&actors[0], "faepower attack");
    assert(pcs[0].powers[FAE_ATTACK] == 1 && actors[0].primal == primal - 10);
    fae_run(&actors[0], "faepower defense");
    fae_run(&actors[0], "faepower defence");
    assert(pcs[0].powers[FAE_DEFENCE] == 2 && actors[0].primal == primal - 10 - 10 - 20);
    actors[0].primal = 5; quiet();
    fae_run(&actors[0], "faepower attack");
    assert(pcs[0].powers[FAE_ATTACK] == 1 && strstr(outputs[0], "costs 20 primal"));
    pcs[0].powers[FAE_ATTACK] = 10; actors[0].primal = 100000; quiet();
    fae_run(&actors[0], "faepower attack");
    assert(pcs[0].powers[FAE_ATTACK] == 10 && strstr(outputs[0], "any more"));

    /* Other classes cannot use Fae commands. */
    fixture(CLASS_MONK, 0, 0, -1, 0);
    do_faepower(&actors[0], "attack");
    assert(strstr(outputs[0], "Huh?"));
}

static void forms_and_resistance(void)
{
    setup(1, 5);
    long hr = char_hitroll(&actors[0]), dr = char_damroll(&actors[0]), ac = char_ac(&actors[0]);
    fae_run(&actors[0], "trueform");
    assert(IS_POLYAFF(&actors[0], POLY_FAE) && IS_AFFECTED(&actors[0], AFF_POLYMORPH));
    assert(IS_VAMPAFF(&actors[0], VAM_CLAWS) && IS_VAMPAFF(&actors[0], VAM_NIGHTSIGHT));
    assert(char_hitroll(&actors[0]) == hr + 150 && char_damroll(&actors[0]) == dr + 150);
    assert(char_ac(&actors[0]) == ac + 200);
    assert(!IS_SET(actors[0].act, PLR_HOLYLIGHT));
    fae_run(&actors[0], "trueform");
    assert(!IS_POLYAFF(&actors[0], POLY_FAE) && !IS_VAMPAFF(&actors[0], VAM_CLAWS));
    assert(char_hitroll(&actors[0]) == hr && actors[0].hitroll == 0);

    /* Defence 5: 10% physical and magic resistance; Earthshield +10%. */
    assert(fae_resistance(&actors[0]) == 10);
    assert(fae_resist(&actors[0], 1000) == 900);
    refresh_equipment_state(&actors[0]);
    assert(pcs[0].atm == 10);
    fae_run(&actors[0], "earthshield");
    assert(fae_resistance(&actors[0]) == 20 && pcs[0].atm == 20);
    assert(fae_resist(&actors[0], 1000) == 800 && fae_resist(&actors[0], -50) == -50);
    long before = actors[0].hit;
    hurt_person(&actors[1], &actors[0], 1000);
    assert(actors[0].hit == before - 800);
    fae_run(&actors[0], "earthshield");
    assert(fae_resistance(&actors[0]) == 10 && pcs[0].atm == 10);
    pcs[0].powers[FAE_DEFENCE] = 10000;           /* corrupt saves stay bounded */
    assert(fae_resistance(&actors[0]) == 20);
    pcs[0].powers[FAE_DEFENCE] = 0;
    assert(fae_resistance(&actors[0]) == 0 && fae_resist(&actors[0], 77) == 77);
}

static void attacks(void)
{
    setup(2, 0);
    long hp = actors[1].hit;
    fae_run(&actors[0], "wingslice beta");
    assert(actors[1].hit < hp && actors[0].fighting == &actors[1]);

    /* Faestorm needs trueform and battle. */
    setup(5, 0);
    quiet(); fae_run(&actors[0], "faestorm fire");
    assert(strstr(outputs[0], "under the glamour"));
    fae_run(&actors[0], "trueform");
    quiet(); fae_run(&actors[0], "faestorm fire");
    assert(strstr(outputs[0], "power of battle"));
    actors[0].damroll = 300;
    fae_run(&actors[0], "wingslice beta");
    for (int n = 0; n < 3; n++)
    {
	static const char *const storm[] = { "faestorm fire", "faestorm ice", "faestorm lightning" };
	hp = actors[1].hit;
	fae_run(&actors[0], storm[n]);
	assert(actors[1].hit < hp);
    }
    quiet(); fae_run(&actors[0], "faestorm wind");
    assert(strstr(outputs[0], "Syntax: faestorm"));
    pcs[0].powers[FAE_ATTACK] = 3; quiet();
    fae_run(&actors[0], "faestorm ice");
    assert(strstr(outputs[0], "Elemental Attack 4 to wield a faestorm of ice"));

    /* Wail, and the shared safety rules (safe rooms for low status). */
    setup(8, 0); actors[0].damroll = 100;
    hp = actors[1].hit;
    fae_run(&actors[0], "wail beta");
    assert(actors[1].hit < hp);
    setup(8, 0); SET_BIT(room.room_flags, ROOM_SAFE);
    actors[0].status = actors[1].status = 0; hp = actors[1].hit;
    fae_run(&actors[0], "wail beta");
    assert(actors[1].hit == hp && actors[0].fighting == NULL);
    fae_run(&actors[0], "wingslice beta");
    assert(actors[1].hit == hp && actors[0].wait == 0);
    REMOVE_BIT(room.room_flags, ROOM_SAFE);
    setup(2, 0); quiet();
    fae_run(&actors[0], "wingslice alpha");
    assert(strstr(outputs[0], "Not on yourself"));
}

static void soar(void)
{
    static ROOM_INDEX_DATA far;
    setup(7, 0);
    memset(&far, 0, sizeof far); far.vnum = 902; far.light = 1; far.area = &area;
    far.name = "Far away"; far.description = "Far.\n\r";
    /* Move gamma to another room. */
    actors[1].next_in_room = NULL; far.people = &actors[2]; actors[2].in_room = &far;
    quiet(); fae_run(&actors[0], "soar gamma");
    assert(strstr(outputs[0], "under the glamour"));
    fae_run(&actors[0], "trueform");
    quiet(); fae_run(&actors[0], "soar gamma");
    assert(actors[0].in_room == &room && strstr(outputs[0], "unable to focus"));
    SET_BIT(actors[2].extra, EXTRA_SUMMON);
    actors[0].fight_timer = 5; quiet();
    fae_run(&actors[0], "soar gamma");
    assert(actors[0].in_room == &room && strstr(outputs[0], "recover"));
    actors[0].fight_timer = 0;
    fae_run(&actors[0], "soar gamma");
    assert(actors[0].in_room == &far);
}

static void equipment_and_channel(void)
{
    setup(0, 0);
    quiet(); fae_run(&actors[0], "faeequipment");
    assert(strstr(outputs[0], "Crown, Cape"));
    long primal = actors[0].primal, quest = pcs[0].quest;
    quiet(); fae_run(&actors[0], "faeequipment crown");
    /* The unit fixture has no relic area loaded: nothing is charged. */
    assert(strstr(outputs[0], "template is missing"));
    assert(actors[0].primal == primal && pcs[0].quest == quest);
    actors[0].primal = 10; quiet();
    fae_run(&actors[0], "faeequipment crown");
    assert(strstr(outputs[0], "100 points of primal"));

    /* With the template present the relic is made, owned and charged. */
    static OBJ_INDEX_DATA crown;
    memset(&crown, 0, sizeof crown);
    crown.vnum = OBJ_VNUM_FAE_CROWN; crown.item_type = ITEM_ARMOR;
    crown.wear_flags = ITEM_TAKE | ITEM_WEAR_HEAD; crown.weight = 1;
    crown.name = "fae crown relic"; crown.short_descr = "a crown of woven thorns";
    crown.description = "A crown lies here."; crown.area = &area;
    long bucket = OBJ_VNUM_FAE_CROWN % MAX_KEY_HASH;
    OBJ_INDEX_DATA *saved = obj_index_hash[bucket];
    crown.next = saved; obj_index_hash[bucket] = &crown;
    actors[0].primal = 1000; quiet();
    fae_run(&actors[0], "faeequipment crown");
    obj_index_hash[bucket] = saved;
    assert(actors[0].carrying != NULL && actors[0].carrying->pIndexData == &crown);
    assert(!str_cmp(actors[0].carrying->questowner, "alpha"));
    assert(actors[0].primal == 900 && pcs[0].quest == quest - 400);
    extract_obj(actors[0].carrying);

    /* windwhisper reaches only Fae. */
    setup(0, 0); actors[1].class = CLASS_FAE;
    fae_run(&actors[0], "windwhisper hello leaves");
    assert(strstr(outputs[1], "hello leaves") && !strstr(outputs[2], "hello leaves"));
    quiet(); fae_run(&actors[2], "windwhisper hi");
    assert(!strstr(outputs[0], "hi'") && !strstr(outputs[1], "hi'"));

    /* Scry and readaura come free to the Fae. */
    setup(0, 0); quiet();
    fae_run(&actors[0], "readaura beta");
    assert(!strstr(outputs[0], "Huh?"));
}

static void no_hybrids(void)
{
    static const char *const tries[] = { "selfbrid", "selfbrid monk", "selfbrid list",
        "selfbrid vampire confirm", "selfbrid info", NULL };
    for (int n = 0; tries[n] != NULL; n++)
    {
	setup(5, 5);
	fae_run(&actors[0], tries[n]);
	assert(actors[0].class == CLASS_FAE && !pcs[0].hybrid_present);
	assert(strstr(outputs[0], "The Fae cannot take a second class."));
	assert(pcs[0].powers[FAE_ATTACK] == 5 && pcs[0].powers[FAE_DEFENCE] == 5);
    }
}

static void courts(void)
{
    /* Storm ranks: the court's own at 3, the others at 4 and 5. */
    static const long want[4][4] =
    {
	{ 0, 3, 4, 5 },   /* no court: fire 3, ice 4, lightning 5 */
	{ 0, 3, 4, 5 },   /* fire     */
	{ 0, 4, 3, 5 },   /* ice      */
	{ 0, 4, 5, 3 }    /* lightning */
    };
    for (long court = FAE_CLAN_NONE; court <= FAE_CLAN_LIGHTNING; court++)
    {
	setup_court(0, 0, court);
	for (long storm = FAE_CLAN_FIRE; storm <= FAE_CLAN_LIGHTNING; storm++)
	    assert(fae_storm_rank(&actors[0], storm) == want[court][storm]);
	assert(fae_storm_rank(&actors[0], 0) > FAE_MAX_RANK && fae_storm_rank(&actors[0], 9) > FAE_MAX_RANK);
    }

    /* A Lightning Fae at Attack 3 calls lightning but not fire. */
    setup_court(3, 0, FAE_CLAN_LIGHTNING);
    actors[0].damroll = 300;
    fae_run(&actors[0], "trueform");
    fae_run(&actors[0], "wingslice beta");
    long hp = actors[1].hit;
    quiet(); fae_run(&actors[0], "faestorm fire");
    assert(actors[1].hit == hp && strstr(outputs[0], "Elemental Attack 4"));
    fae_run(&actors[0], "faestorm lightning");
    assert(actors[1].hit < hp);

    /* The court's storm strikes half again as hard: the same fire storm
     * from a Fire Fae and from a Fae with no court. */
    long dealt[2];
    for (int c = 0; c < 2; c++)
    {
	setup_court(5, 0, c ? FAE_CLAN_FIRE : FAE_CLAN_NONE);
	actors[0].damroll = 200;
	fae_run(&actors[0], "trueform");
	fae_run(&actors[0], "wingslice beta");
	hp = actors[1].hit = actors[1].max_hit;
	fae_run(&actors[0], "faestorm fire");
	long best = hp - actors[1].hit;
	dealt[c] = best;
    }
    assert(dealt[0] > 0 && dealt[1] == dealt[0] + dealt[0] / 2);

    /* faepower court: once, for a Fae made without one. */
    setup(0, 0);
    quiet(); fae_run(&actors[0], "faepower");
    assert(strstr(outputs[0], "You have no court"));
    quiet(); fae_run(&actors[0], "faepower court storm");
    assert(fae_clan(&actors[0]) == FAE_CLAN_NONE && strstr(outputs[0], "Syntax: faepower court"));
    fae_run(&actors[0], "faepower court fire");
    assert(fae_clan(&actors[0]) == FAE_CLAN_FIRE && !strcmp(actors[0].clan, "Fire Court"));
    quiet(); fae_run(&actors[0], "faepower court ice");
    assert(fae_clan(&actors[0]) == FAE_CLAN_FIRE && strstr(outputs[0], "already belong"));
    quiet(); fae_run(&actors[0], "faepower");
    assert(strstr(outputs[0], "Fire Court"));

    /* Corrupt saved courts read as none; who shows the court. */
    setup_court(0, 0, FAE_CLAN_ICE);
    pcs[0].powers[FAE_CLAN] = 99;
    assert(fae_clan(&actors[0]) == FAE_CLAN_NONE);
    pcs[0].powers[FAE_CLAN] = FAE_CLAN_ICE;
    quiet(); fae_run(&actors[0], "who");
    assert(strstr(outputs[0], "Ice Fae"));
}

int main(void)
{
    joining();
    training();
    forms_and_resistance();
    attacks();
    soar();
    equipment_and_channel();
    no_hybrids();
    courts();
    puts("Fae: joining, courts, training, forms, resistance, attacks, soar, equipment and channel passed.");
    return 0;
}
