/* Secondary Werewolf completion: gift ranks, rage and rank in the hybrid
 * record (never the original's breed/auspice/tribes, pcdata->wolf or
 * pcdata->rank); rage, shift, calm and the werewolf form; every gift. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "merc.h"
#include "classes/hybrid/access.h"
#include "classes/hybrid/player.h"
#include "classes/hybrid/passives.h"
#include "classes/hybrid/training.h"
extern void mobile_update(void);
extern char *string_space, *top_string;
extern void init_mm(void);

static ROOM_INDEX_DATA room;
static AREA_DATA area;
static DESCRIPTOR_DATA shell;
static char output[32768];
static OBJ_INDEX_DATA fetish_index;
static MOB_INDEX_DATA guardian_index;
static MOB_INDEX_DATA dummy_index;
static unsigned checks;

static CHAR_DATA *fresh(long primary, long secondary)
{
    memset(&shell, 0, sizeof(shell));
    memset(output, 0, sizeof(output));
    assert(!load_char_obj(&shell, "Absentwolffixture"));
    CHAR_DATA *ch = shell.character;
    free_string(ch->name);
    ch->name = str_dup("Wolffixture");
    ch->desc = &shell;
    shell.connected = CON_PLAYING;
    shell.outbuf = output;
    shell.outsize = sizeof(output);
    ch->level = LEV_AWA;
    ch->position = POS_STANDING;
    ch->class = primary;
    ch->hit = ch->max_hit = 50000;
    ch->mana = ch->max_mana = 50000;
    ch->primal = 3000;
    ch->pcdata->quest = 5000;
    if (secondary != CLASS_NONE)
    {
        HYBRID_STATE state;
        assert(hybrid_secondary_initialize(ch,
            hybrid_by_parents(primary, secondary), &state));
        assert(hybrid_player_attach(ch, &state));
    }
    ch->in_room = &room;
    ch->next = char_list;
    char_list = ch;
    ch->next_in_room = room.people;
    room.people = ch;
    return ch;
}

static void release(CHAR_DATA *ch)
{
    while (ch->carrying) extract_obj(ch->carrying);
    while (room.contents) extract_obj(room.contents);
    assert(char_list == ch && room.people == ch);
    char_list = ch->next;
    room.people = ch->next_in_room;
    ch->next = ch->next_in_room = NULL;
    ch->desc = NULL;
    ch->in_room = NULL;
    free_char(ch);
    shell.character = NULL;
}

static void run(CHAR_DATA *ch, const char *line)
{
    char buf[256];
    snprintf(buf, sizeof(buf), "%s", line);
    shell.outtop = 0;
    output[0] = '\0';
    interpret(ch, buf);
    output[shell.outtop < (int)sizeof(output) ? shell.outtop : 0] = '\0';
}

/* A secondary Werewolf with the Tribe family in full: the selected tribe
 * gift at 5, every other tribe gift at 4, Breed and Auspice at 3. */
static void wolf(CHAR_DATA *ch, long selected_tribe, long rank)
{
    HYBRID_STATE *s = &ch->pcdata->hybrid;
    HYBRID_PROGRESSION *p = &s->secondary_progression;
    p->full_branch = HYBRID_TRAIN_TRIBE;
    p->selected_gifts[2] = selected_tribe;
    for (int i = 0; i <= TRIBE_MAX; ++i) p->tribes[i] = i == selected_tribe ? 5 : 4;
    for (int i = 0; i <= BREED_MAX; ++i) p->breed[i] = 3;
    for (int i = 0; i <= AUSPICE_MAX; ++i) p->auspice[i] = 3;
    p->wolf_rank = rank;
    assert(hybrid_state_valid(s) && hybrid_secondary_ranks_valid(s));
}
#define REC(ch) ((ch)->pcdata->hybrid)

static CHAR_DATA *mob(ROOM_INDEX_DATA *where)
{
    CHAR_DATA *m = create_mobile(&dummy_index);
    char_to_room(m, where);
    return m;
}

static void cleanup_files(void)
{
    unlink("../player/Wolffixture");
    unlink("../backup/Wolffixture");
}

static void ranks_via_getters(void)
{
    /* The native getters return a secondary's capped record rank, so every
     * learned gift effect follows; the original's own arrays never count. */
    CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_WEREWOLF);
    ch->pcdata->tribes[TRIBE_UKTENA] = 5;      /* decoy: not a Werewolf's */
    assert(get_tribe(ch, TRIBE_UKTENA) == 0);
    wolf(ch, TRIBE_CHILDREN_OF_GAIA, 1);
    assert(get_tribe(ch, TRIBE_UKTENA) == 4 && get_tribe(ch, TRIBE_CHILDREN_OF_GAIA) == 5);
    assert(get_breed(ch, BREED_LUPUS) == 3 && get_auspice(ch, AUSPICE_AHROUN) == 3);
    release(ch);
    ch = fresh(CLASS_HIGHLANDER, CLASS_MONK);
    assert(get_tribe(ch, TRIBE_UKTENA) == 0 && get_breed(ch, BREED_LUPUS) == 0);
    release(ch);
    checks += 5;
}

static void rage_and_form(void)
{
    /* A Vampire original: pcdata->wolf is its beast, never the rage. */
    CHAR_DATA *ch = fresh(CLASS_VAMPIRE, CLASS_WEREWOLF);
    wolf(ch, TRIBE_CHILDREN_OF_GAIA, 1);
    for (int i = 0; i < 20 && !IS_SET(ch->act, PLR_WOLFMAN); ++i)
    {
        ch->wait = 0;
        run(ch, "rage");
    }
    assert(IS_SET(ch->act, PLR_WOLFMAN) && ch->pcdata->wolf == 0);
    assert(REC(ch).secondary_rage >= 100 && hybrid_state_valid(&REC(ch)));
    assert(IS_VAMPAFF(ch, VAM_FANGS) && IS_VAMPAFF(ch, VAM_CLAWS));
    assert(strstr(ch->morph, "huge werewolf"));
    long rage = REC(ch).secondary_rage;
    /* Rage on top of the learned bonuses: Stargazers 4 (+40 hitroll);
     * Shadow Lords, Get of Fenris and Philodox 3 (+300 damage cap). */
    assert(hybrid_secondary_passive(ch, HYBRID_PASSIVE_HITROLL, 0) == rage + 40);
    assert(hybrid_secondary_passive(ch, HYBRID_PASSIVE_DAMCAP, 0) ==
           (long)(rage * 1.5) + 300);
    run(ch, "score");
    assert(strstr(output, "You are raging"));
    /* Shift human: Calm (Children of Gaia 1) ends the form. */
    ch->wait = 0;
    run(ch, "shift human");
    assert(!IS_SET(ch->act, PLR_WOLFMAN) && !IS_VAMPAFF(ch, VAM_CLAWS));
    assert(REC(ch).secondary_rage == 0 && ch->pcdata->wolf == 0);
    /* An explicit shift crosses straight into the form. */
    ch->wait = 0;
    run(ch, "shift crinos");
    assert(IS_SET(ch->act, PLR_WOLFMAN) && REC(ch).secondary_rage == 100);
    /* Out of combat, rage ebbs and the form ends below 100. */
    mobile_update();
    assert(REC(ch).secondary_rage == 0 && !IS_SET(ch->act, PLR_WOLFMAN));
    release(ch);
    cleanup_files();

    /* In combat the secondary's rage builds and forces the shift. */
    ch = fresh(CLASS_HIGHLANDER, CLASS_WEREWOLF);
    wolf(ch, TRIBE_RED_TALONS, 1);
    CHAR_DATA *dummy = mob(&room);
    dummy->hit = dummy->max_hit = 1000000000;
    REC(ch).secondary_rage = 95;
    set_fighting(ch, dummy);
    ch->position = POS_FIGHTING;
    mobile_update();
    assert(REC(ch).secondary_rage >= 100 && IS_SET(ch->act, PLR_WOLFMAN));
    stop_fighting(ch, TRUE);
    extract_char(dummy, TRUE);
    /* Calm (Children of Gaia 4 here) drops rage 25-50: below 100 ends it. */
    ch->wait = 0;
    run(ch, "calm");
    assert(!IS_SET(ch->act, PLR_WOLFMAN) && REC(ch).secondary_rage == 0);
    release(ch);
    cleanup_files();

    ch = fresh(CLASS_HIGHLANDER, CLASS_MONK);
    run(ch, "rage");
    assert(strstr(output, "Huh?"));
    run(ch, "shift crinos");
    assert(strstr(output, "Huh?") && !IS_SET(ch->act, PLR_WOLFMAN));
    release(ch);
    checks += 18;
}

static void every_gift(void)
{
    static const struct { const char *cmd; } gifts[] = {
        {"persuasion"}, {"jamtech dummy"}, {"primalanger"}, {"burrow dummy"},
        {"blur"}, {"blissful"}, {"mother self"}, {"wyld"},
        {"breathwyld"}, {"faerielight dummy"}, {"howlbanshee"},
        {"diagnostics dummy"}, {"surge"},
        {"wrath"}, {"falling dummy"}, {"camouflage"}, {"dazzle dummy"},
        {"infest dummy"}, {"paralyzingstare dummy"},
    };
    for (size_t i = 0; i < sizeof(gifts) / sizeof(gifts[0]); ++i)
    {
        CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_MONK);
        run(ch, gifts[i].cmd);
        /* No Werewolf parent: refused (Call of the Wyld only by its rank). */
        assert(strstr(output, "Huh?") || strstr(output, "equire"));
        release(ch);
        ch = fresh(CLASS_HIGHLANDER, CLASS_WEREWOLF);
        run(ch, gifts[i].cmd);                     /* no gifts learned */
        const int refused = strstr(output, "equire") || strstr(output, "need");
        if (!refused) fprintf(stderr, "untrained %s: [%s]\n", gifts[i].cmd, output);
        assert(refused);
        wolf(ch, TRIBE_CHILDREN_OF_GAIA, 1);
        CHAR_DATA *dummy = mob(&room);
        dummy->hit = dummy->max_hit = 1000000000;
        ch->wait = 0;
        run(ch, gifts[i].cmd);
        const int blocked = strstr(output, "Huh?") || strstr(output, "equire") ||
            strstr(output, "You need");
        if (blocked) fprintf(stderr, "trained %s: [%s]\n", gifts[i].cmd, output);
        assert(!blocked);
        (void)dummy;
        stop_fighting(ch, TRUE);
        /* Remove the dummy and anything a gift summoned. */
        for (CHAR_DATA *w = char_list, *next; w; w = next)
        {
            next = w->next;
            if (IS_NPC(w)) extract_char(w, TRUE);
        }
        ch->pcdata->followers = 0;
        if (IS_SET(ch->act, PLR_WOLFMAN)) do_unwerewolf(ch, "");
        release(ch);
        cleanup_files();
        checks += 3;
    }
}

static void shared_senses(void)
{
    CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_WEREWOLF);
    wolf(ch, TRIBE_SILVER_FANGS, 1);
    run(ch, "heighten");
    assert(IS_SET(ch->act, PLR_HOLYLIGHT));
    run(ch, "nightsight");
    assert(IS_VAMPAFF(ch, VAM_NIGHTSIGHT));
    run(ch, "shield");
    assert(IS_MORE(ch, MORE_SHIELDED));
    CHAR_DATA *dummy = mob(&room);
    run(ch, "readaura dummy");
    assert(!strstr(output, "Huh?") && !strstr(output, "equire"));
    run(ch, "shroudnight");
    assert(!strstr(output, "Huh?") && !strstr(output, "equire"));
    run(ch, "howl hello");
    assert(!strstr(output, "aren't on that channel"));
    extract_char(dummy, TRUE);
    release(ch);

    /* A Vampire original without Animalism uses its secondary Lupus 4? No:
     * Lupus stops at 3 outside the focus, so Beast Life is refused. */
    ch = fresh(CLASS_VAMPIRE, CLASS_WEREWOLF);
    wolf(ch, TRIBE_CHILDREN_OF_GAIA, 1);
    run(ch, "beastlife");
    assert(strstr(output, "equire"));
    /* Spirit Guardian from Children of Gaia 5 instead of Necromancy 4. */
    run(ch, "spiritguardian");
    assert(IS_MORE(ch, MORE_GUARDIAN));
    release(ch);

    /* Gear: Werewolf relics are worn, not zapped. */
    ch = fresh(CLASS_HIGHLANDER, CLASS_WEREWOLF);
    wolf(ch, TRIBE_CHILDREN_OF_GAIA, 1);
    OBJ_DATA *fetish = create_object(&fetish_index, 50);
    SET_BIT(fetish->spectype, SITEM_WEREWOLF);
    obj_to_char(fetish, ch);
    equip_char(ch, fetish, WEAR_NECK_1);
    assert(fetish->wear_loc == WEAR_NECK_1);
    release(ch);
    ch = fresh(CLASS_HIGHLANDER, CLASS_MONK);
    fetish = create_object(&fetish_index, 50);
    SET_BIT(fetish->spectype, SITEM_WEREWOLF);
    obj_to_char(fetish, ch);
    equip_char(ch, fetish, WEAR_NECK_1);
    assert(fetish->wear_loc == WEAR_NONE && strstr(output, "zapped"));
    run(ch, "howl hello");
    assert(strstr(output, "aren't on that channel"));
    release(ch);
    checks += 12;
}

static void training(void)
{
    CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_WEREWOLF);
    run(ch, "selfbrid wolf");
    assert(strstr(output, "rank 1; rage 0"));
    ch->primal = 0; ch->exp = 0; ch->mkill = 0;
    run(ch, "selfbrid wolf advance");
    assert(strstr(output, "more primal, experience or kills"));
    assert(REC(ch).secondary_progression.wolf_rank == 1 && ch->pcdata->rank == 0);
    ch->primal = 100000; ch->exp = 100000000; ch->mkill = 100000;
    run(ch, "selfbrid wolf advance");
    assert(strstr(output, "lesson completed"));
    assert(REC(ch).secondary_progression.wolf_rank == 2 && ch->pcdata->rank == 0);
    release(ch);
    cleanup_files();
    checks += 5;
}

/* Prototype strings live in string_space, as boot-loaded ones do, so mobs
 * and objects that share them never free them. */
static char *perm(const char *text)
{
    char *copy = top_string;
    strcpy(copy, text);
    top_string += strlen(text) + 1;
    return copy;
}

int main(void)
{
    char cwd[4096], root[] = "/tmp/anathema-wolf-powers-XXXXXX";
    assert(getcwd(cwd, sizeof(cwd)) && mkdtemp(root) && !chdir(root));
    assert(!mkdir("player", 0700) && !mkdir("backup", 0700) &&
           !mkdir("run", 0700) && !chdir("run"));
    string_space = malloc(4 * 1024 * 1024);
    assert(string_space);
    top_string = string_space;
    current_time = 123456;
    init_mm();
    fpReserve = fopen(NULL_FILE, "r");
    assert(fpReserve);
    room.vnum = 900; room.area = &area; room.name = "Caern fixture";
    room.description = ""; room.light = 1;
    room_index_hash[900 % MAX_KEY_HASH] = &room;

    guardian_index.vnum = MOB_VNUM_GUARDIAN;
    guardian_index.player_name = perm("rat"); guardian_index.short_descr = perm("a rat");
    guardian_index.long_descr = perm("A rat is here."); guardian_index.description = perm("");
    guardian_index.act = ACT_IS_NPC; guardian_index.level = 10;
    mob_index_hash[guardian_index.vnum % MAX_KEY_HASH] = &guardian_index;
    fetish_index.vnum = 30994;
    fetish_index.item_type = ITEM_ARMOR;
    fetish_index.wear_flags = ITEM_TAKE | ITEM_WEAR_NECK;
    fetish_index.name = perm("fetish"); fetish_index.short_descr = perm("a fetish");
    fetish_index.description = perm("A fetish lies here.");
    dummy_index.vnum = 30997;
    dummy_index.player_name = perm("dummy"); dummy_index.short_descr = perm("a dummy");
    dummy_index.long_descr = perm("A dummy stands here."); dummy_index.description = perm("");
    dummy_index.act = ACT_IS_NPC; dummy_index.level = 40;

    ranks_via_getters();
    rage_and_form();
    every_gift();
    shared_senses();
    training();

    assert(!char_list && !room.people && !fclose(fpReserve));
    printf("Secondary Werewolf: %u checks passed (record ranks through the "
           "native getters, own rage, rage/shift/calm, form, rage tick, score, "
           "every gift family, shared senses, Shroud, Spirit Guardian, howl, "
           "gear, rank advancement).\n", checks);
    return 0;
}
