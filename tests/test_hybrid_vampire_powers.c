/* Secondary Vampire completion: clan, disciplines, blood, beast, frenzy and
 * Celerity in the hybrid record (never the original's powers[], blood,
 * beast, pcdata->wolf, pcdata->celerity or vampgen); every discipline's
 * powers; senses; passives; forms; teaching; the selfbrid vampire trainer. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include "merc.h"
#include "classes/hybrid/access.h"
#include "classes/hybrid/build.h"
#include "classes/hybrid/player.h"
#include "classes/hybrid/resources.h"
#include "classes/hybrid/training.h"
extern void mobile_update(void);
extern char *string_space, *top_string;
extern void init_mm(void);
extern long get_speed(CHAR_DATA *ch);

static ROOM_INDEX_DATA room;
static AREA_DATA area;
static DESCRIPTOR_DATA shell, shell2;
static char output[32768], output2[32768];
static MOB_INDEX_DATA dummy_index;
static unsigned checks;

static CHAR_DATA *load(DESCRIPTOR_DATA *d, char *out, size_t size,
                       const char *name, long primary, long secondary)
{
    memset(d, 0, sizeof(*d));
    memset(out, 0, size);
    assert(!load_char_obj(d, "Absentvampfixture"));
    CHAR_DATA *ch = d->character;
    free_string(ch->name);
    ch->name = str_dup(name);
    ch->desc = d;
    d->connected = CON_PLAYING;
    d->outbuf = out;
    d->outsize = (int)size;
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

static CHAR_DATA *fresh(long primary, long secondary)
{
    return load(&shell, output, sizeof(output), "Vampfixture", primary, secondary);
}

static void unlink_char(CHAR_DATA *ch)
{
    CHAR_DATA **p;
    for (p = &char_list; *p && *p != ch; p = &(*p)->next) ;
    assert(*p == ch);
    *p = ch->next;
    if (ch->in_room)
    {
        for (p = &ch->in_room->people; *p && *p != ch; p = &(*p)->next_in_room) ;
        assert(*p == ch);
        *p = ch->next_in_room;
    }
}

static void release(CHAR_DATA *ch)
{
    while (ch->carrying) extract_obj(ch->carrying);
    while (room.contents) extract_obj(room.contents);
    unlink_char(ch);
    ch->next = ch->next_in_room = NULL;
    if (ch->desc) ch->desc->character = NULL;
    ch->desc = NULL;
    ch->in_room = NULL;
    free_char(ch);
}

static void run(CHAR_DATA *ch, const char *line)
{
    char buf[256];
    DESCRIPTOR_DATA *d = ch->desc;
    snprintf(buf, sizeof(buf), "%s", line);
    d->outtop = 0;
    d->outbuf[0] = '\0';
    interpret(ch, buf);
    d->outbuf[d->outtop < d->outsize ? d->outtop : 0] = '\0';
}

/* teachdisc only accepts the player's own socket input, so call it directly. */
static void teach(CHAR_DATA *ch, const char *line)
{
    char buf[256];
    DESCRIPTOR_DATA *d = ch->desc;
    snprintf(buf, sizeof(buf), "%s", line);
    d->outtop = 0;
    d->outbuf[0] = '\0';
    do_teachdisc(ch, buf);
    d->outbuf[d->outtop < d->outsize ? d->outtop : 0] = '\0';
}

/* The clan that holds a discipline, so its focus reaches the native cap 7;
 * Necromancy and Thaumaturgy have none and stop at 5. */
static long clan_for(long disc)
{
    switch (disc)
    {
    case DISC_DOMINATE: case DISC_FORTITUDE: case DISC_PRESENCE: return 1;
    case DISC_OBFUSCATE: return 2;
    case DISC_CELERITY: case DISC_POTENCE: return 3;
    case DISC_QUIETUS: return 4;
    case DISC_ANIMALISM: case DISC_PROTEAN: return 5;
    case DISC_SERPENTIS: return 6;
    case DISC_OBTENEBRATION: return 7;
    case DISC_AUSPEX: case DISC_VICISSITUDE: return 8;
    case DISC_CHIMERSTRY: return 9;
    default: return 3;
    }
}

/* A secondary with one discipline in full at a given rank and a full pool. */
static void vamp(CHAR_DATA *ch, long disc, long rank)
{
    HYBRID_STATE *s = &ch->pcdata->hybrid;
    if (!s->secondary_build) assert(hybrid_secondary_build_choose(s, clan_for(disc)));
    s->secondary_progression.full_branch = disc;
    s->secondary_powers[disc] = rank > 0 ? rank : -1;
    s->secondary_blood[BLOOD_CURRENT] = s->secondary_blood[BLOOD_POOL];
    assert(hybrid_state_valid(s) && hybrid_secondary_ranks_valid(s) &&
           hybrid_live_secondary(ch));
}
#define REC(ch) ((ch)->pcdata->hybrid)

static CHAR_DATA *mob(ROOM_INDEX_DATA *where)
{
    CHAR_DATA *m = create_mobile(&dummy_index);
    char_to_room(m, where);
    return m;
}

static void clear_mobs(CHAR_DATA *ch)
{
    stop_fighting(ch, TRUE);
    for (CHAR_DATA *w = char_list, *next; w; w = next)
    {
        next = w->next;
        if (IS_NPC(w)) extract_char(w, TRUE);
    }
    if (ch->in_room != &room) { char_from_room(ch); char_to_room(ch, &room); }
}

static void cleanup_files(void)
{
    unlink("../player/Vampfixture");
    unlink("../backup/Vampfixture");
    unlink("../player/Teacherfixture");
    unlink("../backup/Teacherfixture");
}

static int refused(void)
{
    return strstr(output, "require") || strstr(output, "Huh?") ||
           strstr(output, "not trained high enough") || strstr(output, "don't have any") ||
           strstr(output, "cannot use blood magic");
}

static void training(void)
{
    CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_VAMPIRE);
    run(ch, "awe");
    assert(strstr(output, "Huh?"));                 /* no clan: not live */
    run(ch, "selfbrid vampire");
    assert(strstr(output, "clan not chosen") && strstr(output, "blood 0/300") &&
           strstr(output, "beast 20"));
    run(ch, "selfbrid vampire clan brujah");
    assert(strstr(output, "Repeat with confirm") && !REC(ch).secondary_build);
    run(ch, "selfbrid vampire clan brujah confirm");
    assert(REC(ch).secondary_build == 3);
    assert(hybrid_power_parent(ch, CLASS_VAMPIRE) && !ch->pcdata->powers[DISC_CELERITY]);
    run(ch, "selfbrid vampire celerity gain");
    assert(strstr(output, "full discipline before training"));
    run(ch, "selfbrid vampire focus celerity confirm");
    assert(REC(ch).secondary_progression.full_branch == DISC_CELERITY);
    long primal = ch->primal;
    run(ch, "selfbrid vampire celerity gain");
    assert(strstr(output, "lesson completed"));
    assert(REC(ch).secondary_powers[DISC_CELERITY] == 1 && ch->primal == primal - 5);
    assert(ch->pcdata->powers[DISC_CELERITY] == 0);
    primal = ch->primal;
    run(ch, "selfbrid vampire auspex gain");        /* basic, out of clan: 15 x rank */
    assert(REC(ch).secondary_powers[DISC_AUSPEX] == 1 && ch->primal == primal - 15);
    run(ch, "selfbrid vampire quietus gain");       /* locked: needs a teacher */
    assert(strstr(output, "teachdisc") && REC(ch).secondary_powers[DISC_QUIETUS] == 0);
    run(ch, "selfbrid vampire");
    assert(strstr(output, "clan brujah") && strstr(output, "celerity      : 1/7") &&
           strstr(output, "quietus       : not known"));
    release(ch);

    ch = fresh(CLASS_VAMPIRE, CLASS_MONK);
    run(ch, "selfbrid vampire");
    assert(strstr(output, "original parent"));
    release(ch);
    cleanup_files();
    checks += 16;
}

/* A native Vampire teaches a locked discipline to a secondary student,
 * unlocking the record's bank, never the student's powers[]. */
static void teaching(void)
{
    CHAR_DATA *student = fresh(CLASS_HIGHLANDER, CLASS_VAMPIRE);
    vamp(student, DISC_CELERITY, 1);
    CHAR_DATA *teacher = load(&shell2, output2, sizeof(output2), "Teacherfixture",
                              CLASS_VAMPIRE, CLASS_NONE);
    teacher->pcdata->powers[DISC_QUIETUS] = 3;
    teach(teacher, "Vampfixture quietus");
    assert(strstr(output2, "Lesson offered"));
    teach(student, "accept Teacherfixture quietus");
    assert(strstr(output, "selfbrid vampire"));
    assert(REC(student).secondary_powers[DISC_QUIETUS] == -1);
    assert(student->pcdata->powers[DISC_QUIETUS] == 0);
    run(student, "selfbrid vampire quietus gain");
    assert(REC(student).secondary_powers[DISC_QUIETUS] == 1);
    release(teacher);
    release(student);
    cleanup_files();
    checks += 5;
}

static void every_power(void)
{
    static const struct { const char *cmd; long disc, rank; } powers[] = {
        {"pigeon dummy", DISC_ANIMALISM, 1},
        {"beckoning wolf", DISC_ANIMALISM, 2},
        {"beastwithin dummy", DISC_ANIMALISM, 4},
        {"succulence", DISC_ANIMALISM, 5},
        {"frenzytrigger dummy", DISC_ANIMALISM, 6},
        {"heighten", DISC_AUSPEX, 1},
        {"lifescan dummy", DISC_AUSPEX, 2},
        {"scry dummy", DISC_AUSPEX, 3},
        {"unveil dummy", DISC_AUSPEX, 4},
        {"mindblast dummy", DISC_AUSPEX, 7},
        {"celerity", DISC_CELERITY, 1},
        {"horrid", DISC_CHIMERSTRY, 7},
        {"command dummy smile", DISC_DOMINATE, 1},
        {"possession dummy", DISC_DOMINATE, 3},
        {"thanatopsis dummy", DISC_NECROMANCY, 1},
        {"preserve", DISC_NECROMANCY, 2},
        {"spiritguardian", DISC_NECROMANCY, 4},
        {"vanish", DISC_OBFUSCATE, 1},
        {"mask dummy", DISC_OBFUSCATE, 2},
        {"mindblock", DISC_OBFUSCATE, 6},
        {"shroudnight", DISC_OBTENEBRATION, 1},
        {"armsabyss", DISC_OBTENEBRATION, 2},
        {"shadowbody", DISC_OBTENEBRATION, 3},
        {"tenebrous", DISC_OBTENEBRATION, 7},
        {"awe", DISC_PRESENCE, 1},
        {"dreadgaze dummy", DISC_PRESENCE, 2},
        {"majesty", DISC_PRESENCE, 5},
        {"nightsight", DISC_PROTEAN, 1},
        {"claws", DISC_PROTEAN, 2},
        {"earthmeld", DISC_PROTEAN, 3},
        {"change bat", DISC_PROTEAN, 4},
        {"silencedeath", DISC_QUIETUS, 1},
        {"weakness dummy", DISC_QUIETUS, 2},
        {"spit dummy", DISC_QUIETUS, 5},
        {"eyesoftheserpent dummy", DISC_SERPENTIS, 1},
        {"tongue dummy", DISC_SERPENTIS, 2},
        {"serpent", DISC_SERPENTIS, 4},
        {"tasteblood dummy", DISC_THAUMATURGY, 1},
        {"potency", DISC_THAUMATURGY, 3},
        {"malleable dummy", DISC_VICISSITUDE, 1},
        {"zuloform", DISC_VICISSITUDE, 5},
        {"fist", DISC_POTENCE, 7},
    };
    for (size_t i = 0; i < sizeof(powers) / sizeof(powers[0]); ++i)
    {
        if (getenv("VDEBUG")) fprintf(stderr, "cmd %s\n", powers[i].cmd);
        CHAR_DATA *ch = fresh(CLASS_SORCERER, CLASS_MONK);
        run(ch, powers[i].cmd);
        if (!refused() && !strstr(output, "Mantra")) fprintf(stderr, "no parent %s: [%s]\n", powers[i].cmd, output);
        assert(refused() || strstr(output, "Mantra"));   /* no Vampire parent */
        release(ch);
        ch = fresh(CLASS_SORCERER, CLASS_VAMPIRE);
        ch->pcdata->powers[powers[i].disc] = 7;       /* decoy: not the record's */
        vamp(ch, powers[i].disc, powers[i].rank - 1);
        CHAR_DATA *dummy = mob(&room);
        dummy->hit = dummy->max_hit = 1000000000;
        run(ch, powers[i].cmd);
        if (!refused()) fprintf(stderr, "untrained %s: [%s]\n", powers[i].cmd, output);
        assert(refused());
        vamp(ch, powers[i].disc, powers[i].rank);
        ch->wait = 0;
        run(ch, powers[i].cmd);
        if (refused()) fprintf(stderr, "trained %s: [%s]\n", powers[i].cmd, output);
        assert(!refused());
        assert(ch->blood[BLOOD_CURRENT] == 0 || ch->blood[BLOOD_CURRENT] == ch->blood[BLOOD_POOL]);
        clear_mobs(ch);
        release(ch);
        cleanup_files();
        checks += 3;
    }
}

static void resources(void)
{
    /* Celerity: the record's blood and timer, never pcdata->celerity. */
    CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_VAMPIRE);
    vamp(ch, DISC_CELERITY, 4);
    ch->blood[BLOOD_CURRENT] = 77; ch->beast = 55; ch->pcdata->wolf = 0;  /* decoys */
    REC(ch).secondary_blood[BLOOD_CURRENT] = 100;
    long speed = get_speed(ch), avoid = avoidblow(ch), hit = char_hitroll(ch);
    run(ch, "celerity");
    assert(strstr(output, "supernatural speed"));
    assert(hybrid_speed_timer(ch, CLASS_VAMPIRE) == 50 && ch->pcdata->celerity == 0);
    assert(REC(ch).secondary_blood[BLOOD_CURRENT] == 90 && ch->blood[BLOOD_CURRENT] == 77);
    assert(get_speed(ch) == speed - 4);
    assert(avoidblow(ch) == avoid + 20 && char_hitroll(ch) == hit + 80);
    for (int i = 0; i < 49; ++i) assert(!hybrid_secondary_celerity_second(ch));
    assert(hybrid_secondary_celerity_second(ch) && hybrid_speed_timer(ch, CLASS_VAMPIRE) == 0);
    /* Renewal in combat from the record's blood. */
    run(ch, "celerity renew");
    run(ch, "celerity");
    for (int i = 0; i < 49; ++i) hybrid_secondary_celerity_second(ch);
    ch->position = POS_FIGHTING;
    assert(!hybrid_secondary_celerity_second(ch));
    assert(hybrid_speed_timer(ch, CLASS_VAMPIRE) == 60 &&
           REC(ch).secondary_blood[BLOOD_CURRENT] == 70);
    ch->position = POS_STANDING;
    run(ch, "score");
    assert(strstr(output, "Blood:    70/300") && strstr(output, "Beast: 20"));
    release(ch);

    /* Frenzy is the record's rage: frenzytrigger on oneself, decay by tick,
     * hitroll/damroll + the record's beast; the original's wolf untouched. */
    ch = fresh(CLASS_MONK, CLASS_VAMPIRE);
    vamp(ch, DISC_ANIMALISM, 6);
    long dr = char_damroll(ch);
    run(ch, "frenzytrigger self");
    assert(REC(ch).secondary_rage > 0 && ch->pcdata->wolf == 0);
    assert(char_damroll(ch) == dr + 20);
    assert(hybrid_secondary_rage_value(ch) == REC(ch).secondary_rage);
    run(ch, "fangs");
    assert(strstr(output, "beast won't let you"));
    run(ch, "serenity");
    assert(REC(ch).secondary_rage == 0);
    release(ch);

    /* Potency widens the record's pool while it lasts, never the native one. */
    ch = fresh(CLASS_SORCERER, CLASS_VAMPIRE);
    vamp(ch, DISC_THAUMATURGY, 3);
    ch->blood[BLOOD_POOL] = 100; ch->blood[BLOOD_CURRENT] = 40;
    run(ch, "potency");
    assert(REC(ch).secondary_blood[BLOOD_POOL] == 400 &&
           ch->blood[BLOOD_POOL] == 100 && hybrid_live_secondary(ch));
    affect_strip(ch, gsn_potency);
    assert(REC(ch).secondary_blood[BLOOD_POOL] == 300 &&
           REC(ch).secondary_blood[BLOOD_CURRENT] <= 300 && hybrid_live_secondary(ch));
    release(ch);

    /* Upkeep: an obfuscated secondary pays from its own pool each tick. */
    ch = fresh(CLASS_HIGHLANDER, CLASS_VAMPIRE);
    vamp(ch, DISC_OBFUSCATE, 1);
    ch->blood[BLOOD_CURRENT] = 50;
    REC(ch).secondary_blood[BLOOD_CURRENT] = 2;
    SET_BIT(ch->vampaff, VAM_OBFUSCATE);
    for (int i = 0; i < 40; ++i) mobile_update();
    assert(REC(ch).secondary_blood[BLOOD_CURRENT] == 0 && !IS_VAMPAFF(ch, VAM_OBFUSCATE));
    assert(ch->blood[BLOOD_CURRENT] == 50);
    release(ch);
    cleanup_files();
    checks += 25;
}

static void passives_and_senses(void)
{
    /* Potence: weapon multiplier (larger of two parents), damroll once. */
    CHAR_DATA *ch = fresh(CLASS_HIGHLANDER, CLASS_VAMPIRE);
    vamp(ch, DISC_POTENCE, 0);
    long dr = char_damroll(ch);
    assert(class_weapon_damage(ch, 1000) == 1000);
    vamp(ch, DISC_POTENCE, 3);
    assert(class_weapon_damage(ch, 1000) == 2200);
    assert(char_damroll(ch) == dr + 60);
    release(ch);

    ch = fresh(CLASS_MONK, CLASS_VAMPIRE);
    ch->pcdata->monk[MONK_ART] = 7;                   /* native 2.5x is larger */
    vamp(ch, DISC_POTENCE, 3);
    assert(class_weapon_damage(ch, 1000) == 2500);
    release(ch);

    /* Fortitude soak counted once. */
    ch = fresh(CLASS_HIGHLANDER, CLASS_VAMPIRE);
    vamp(ch, DISC_FORTITUDE, 0);
    long soak = get_soak(ch);
    vamp(ch, DISC_FORTITUDE, 2);
    assert(get_soak(ch) == soak + 150);
    release(ch);

    /* Senses: the record's Auspex/Protean/Obfuscate; untrained gives none. */
    ch = fresh(CLASS_SORCERER, CLASS_VAMPIRE);
    vamp(ch, DISC_AUSPEX, 0);
    run(ch, "heighten");
    assert(!IS_SET(ch->act, PLR_HOLYLIGHT));
    vamp(ch, DISC_AUSPEX, 3);
    run(ch, "heighten");
    assert(IS_SET(ch->act, PLR_HOLYLIGHT));
    ch->mana = 1000;
    CHAR_DATA *dummy = mob(&room);
    run(ch, "scry dummy");
    assert(!strstr(output, "Huh?") && !strstr(output, "require") && ch->mana == 1000);
    extract_char(dummy, TRUE);
    run(ch, "vamptalk hello");
    assert(!strstr(output, "aren't on that channel"));
    release(ch);

    ch = fresh(CLASS_SORCERER, CLASS_MONK);
    run(ch, "vamptalk hello");
    assert(strstr(output, "aren't on that channel"));
    release(ch);
    cleanup_files();
    checks += 11;
}

static void forms(void)
{
    /* A Werewolf original's shift and a Vampire form never stack. */
    CHAR_DATA *ch = fresh(CLASS_WEREWOLF, CLASS_VAMPIRE);
    vamp(ch, DISC_VICISSITUDE, 5);
    SET_BIT(ch->act, PLR_WOLFMAN);
    run(ch, "zuloform");
    assert(strstr(output, "another form") && !IS_POLYAFF(ch, POLY_ZULO));
    REMOVE_BIT(ch->act, PLR_WOLFMAN);
    run(ch, "zuloform");
    assert(IS_POLYAFF(ch, POLY_ZULO));
    ch->pcdata->wolf = 150;
    do_werewolf(ch, "");
    assert(!IS_SET(ch->act, PLR_WOLFMAN));
    run(ch, "zuloform");
    assert(!IS_POLYAFF(ch, POLY_ZULO));
    release(ch);

    /* A Ninja original's Orimasu owns pcdata->regenerate. */
    ch = fresh(CLASS_NINJA, CLASS_VAMPIRE);
    vamp(ch, DISC_CELERITY, 1);
    run(ch, "regenerate");
    assert(strstr(output, "Ninja regeneration") && ch->pcdata->regenerate == 0);
    release(ch);
    ch = fresh(CLASS_SORCERER, CLASS_VAMPIRE);
    vamp(ch, DISC_CELERITY, 1);
    run(ch, "regenerate");
    assert(ch->pcdata->regenerate == 10);
    release(ch);
    cleanup_files();
    checks += 6;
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
    char cwd[4096], root[] = "/tmp/anathema-vampire-powers-XXXXXX";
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
    room.vnum = 900; room.area = &area; room.name = "Haven fixture";
    room.description = ""; room.light = 1;
    room_index_hash[900 % MAX_KEY_HASH] = &room;

    dummy_index.vnum = 30997;
    dummy_index.player_name = perm("dummy"); dummy_index.short_descr = perm("a dummy");
    dummy_index.long_descr = perm("A dummy stands here."); dummy_index.description = perm("");
    dummy_index.act = ACT_IS_NPC; dummy_index.level = 40;

    gsn_potency = skill_lookup("blood potency");
    assert(gsn_potency > 0);

    training();
    teaching();
    every_power();
    resources();
    passives_and_senses();
    forms();

    assert(!char_list && !room.people && !fclose(fpReserve));
    printf("Secondary Vampire: %u checks passed (clan, focus and discipline "
           "lessons, teaching a secondary, record disciplines over native "
           "decoys, every discipline's powers, own blood/beast/frenzy/Celerity "
           "and ticks, passives counted once, larger weapon multiplier, "
           "senses, channel, forms never stacking, regeneration).\n", checks);
    return 0;
}
