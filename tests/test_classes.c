/*
 * Isolated autoclass regressions with synthetic characters only.
 * From mudfix (compile sequentially):
 * cc -std=gnu17 -O0 -ffunction-sections -fdata-sections \
 *   tests/test_classes.c -Wl,--gc-sections -o /tmp/test_classes
 * /tmp/test_classes
 * Add -fsanitize=address,undefined -fno-omit-frame-pointer for sanitizers.
 */
#include "../Genesis/src/clan.c"
#include <assert.h>
#include <ctype.h>
#include <strings.h>

/* The Fae module is outside this isolated fixture; mirror its entry points. */
bool fae_requirements(CHAR_DATA *ch)
{
    return raw_stat(ch, STAT_STR) >= 2 && raw_stat(ch, STAT_DEX) >= 3
        && raw_stat(ch, STAT_CON) >= 2 && raw_stat(ch, STAT_INT) >= 2
        && raw_stat(ch, STAT_WIS) >= 3;
}
long fae_clan_lookup(const char *name)
{
    if (name == NULL || !name[0]) return FAE_CLAN_NONE;
    if (!strncasecmp(name, "fire", strlen(name))) return FAE_CLAN_FIRE;
    if (!strncasecmp(name, "ice", strlen(name))) return FAE_CLAN_ICE;
    if (!strncasecmp(name, "lightning", strlen(name))) return FAE_CLAN_LIGHTNING;
    return FAE_CLAN_NONE;
}
const char *fae_clan_name(long court)
{
    return court == FAE_CLAN_FIRE ? "Fire Court" : court == FAE_CLAN_ICE ? "Ice Court" :
        court == FAE_CLAN_LIGHTNING ? "Lightning Court" : "";
}
long fae_clan(const CHAR_DATA *ch) { (void)ch; return FAE_CLAN_NONE; }
void fae_initialize(CHAR_DATA *ch, long court)
{
    ch->class = CLASS_FAE;
    ch->pcdata->powers[FAE_CLAN] = court;
    ch->pcdata->powers[FAE_ATTACK] = ch->pcdata->powers[FAE_DEFENCE] = 0;
    ch->pcdata->powers[FAE_FLAGS] = 0;
}
long fae_resistance(const CHAR_DATA *ch) { (void)ch; return 0; }
/* Werewolf tribe clans live in werewolf.c; mirror them for this fixture. */
static const char *const fixture_tribes[] = { "Black Furies", "Bone Gnawers",
    "Children of Gaia", "Fianna", "Get of Fenris", "Glass Walkers", "Red Talons",
    "Shadow Lords", "Silent Striders", "Silver Fangs", "Stargazers", "Uktena", "Wendigos" };
char *gift_tribe_name(int gift_no)
{
    return (char *)(gift_no >= 0 && gift_no <= TRIBE_MAX ? fixture_tribes[gift_no] : "None");
}
long werewolf_tribe_lookup(const char *name)
{
    char want[64]; size_t n = 0;
    for (; name && *name && n + 1 < sizeof want; name++) if (*name != ' ') want[n++] = (char)tolower((unsigned char)*name);
    want[n] = 0;
    if (n < 3) return -1;
    for (long t = 0; t <= TRIBE_MAX; t++) {
        char have[64]; size_t k = 0;
        for (const char *f = fixture_tribes[t]; *f && k + 1 < sizeof have; f++) if (*f != ' ') have[k++] = (char)tolower((unsigned char)*f);
        have[k] = 0;
        if (!strncmp(want, have, n)) return t;
    }
    return -1;
}
void werewolf_join_tribe(CHAR_DATA *ch, long tribe)
{
    ch->pcdata->tgift[2] = tribe;
    if (ch->clan == NULL || !ch->clan[0]) { free_string(ch->clan); ch->clan = str_dup(fixture_tribes[tribe]); }
}

static char output[8192];
static char *owned_string;
static int duplicates, releases;
long gsn_potency;
bool is_affected(CHAR_DATA *ch, long sn)
{
    (void)ch;
    (void)sn;
    return FALSE; /* This isolated class-selection fixture has no affects. */
}

char *one_argument(char *argument, char *word)
{
    while (isspace((unsigned char)*argument))
        ++argument;
    while (*argument && !isspace((unsigned char)*argument))
        *word++ = tolower((unsigned char)*argument++);
    *word = '\0';
    while (isspace((unsigned char)*argument))
        ++argument;
    return argument;
}

bool str_cmp(const char *a, const char *b)
{
    return strcasecmp(a, b) != 0;
}

void send_to_char(const char *message, CHAR_DATA *ch)
{
    (void)ch;
    assert(strlen(output) + strlen(message) < sizeof(output));
    strcat(output, message);
}

/* Match ordinary, unswitched characters; no descriptor fixtures are needed. */
long get_trust(CHAR_DATA *ch)
{
    return IS_NPC(ch) ? 1 : ch->level;
}

long get_disc(CHAR_DATA *ch, long disc) { return ch->pcdata->powers[disc]; }
/* No hybrid records here: never a secondary Vampire. */
int hybrid_vamp_secondary(const CHAR_DATA *ch) { (void)ch; return 0; }
void do_wwpowers(CHAR_DATA *ch, char *arg)
{ (void)arg; send_to_char("Werewolf listing\n", ch); }
void do_magepowers(CHAR_DATA *ch, char *arg)
{ (void)arg; send_to_char("Mage listing\n", ch); }

/* Isolate the selection thresholds from the separate stat-cap calculation. */
int raw_stat(CHAR_DATA *ch, int stat)
{
    assert(stat >= STAT_STR && stat <= STAT_WIS);
    return ch->stats[stat];
}

/* Enforce the production string ownership contract, including replacement. */
char *str_dup(const char *text)
{
    assert(text != NULL && owned_string == NULL);
    owned_string = malloc(strlen(text) + 1);
    assert(owned_string != NULL);
    strcpy(owned_string, text);
    ++duplicates;
    return owned_string;
}

void free_string(char *text)
{
    assert(text != NULL && text == owned_string);
    free(text);
    owned_string = NULL;
    ++releases;
}

static void fixture(CHAR_DATA *ch, PC_DATA *pc)
{
    int i;
    assert(owned_string == NULL);
    memset(ch, 0, sizeof(*ch));
    memset(pc, 0, sizeof(*pc));
    ch->pcdata = pc;
    ch->class = CLASS_NONE;
    ch->level = LEV_AWA;
    ch->mkill = 5;
    for (i = 0; i < 5; ++i)
        ch->stats[i] = 4;
    for (i = 0; i < 3; ++i)
        pc->cland[i] = 42;
    duplicates = releases = 0;
    ch->clan = str_dup("Previous affiliation");
    output[0] = '\0';
}

static void reject(CHAR_DATA *ch, char *command, const char *message)
{
    CHAR_DATA before = *ch;
    PC_DATA before_pc;
    if (ch->pcdata != NULL)
        before_pc = *ch->pcdata;
    do_autoclass(ch, command);
    assert(memcmp(ch, &before, sizeof(*ch)) == 0);
    if (ch->pcdata != NULL)
        assert(memcmp(ch->pcdata, &before_pc, sizeof(before_pc)) == 0);
    assert(duplicates == 1 && releases == 0);
    assert(strstr(output, message) != NULL);
}

static void check_clan(CHAR_DATA *ch, const char *name)
{
    char first;
    assert(duplicates == 2 && releases == 1);
    assert(ch->clan == owned_string);
    assert(strcmp(ch->clan, name) == 0);
    /* Selected names must be owned, writable strings, not string literals. */
    first = ch->clan[0];
    ch->clan[0] = '?';
    ch->clan[0] = first;
}

static void test_prerequisites(void)
{
    static const struct {
        char *command;
        long class;
        int minimum[5];
    } cases[] = {
        {"vampire ventrue", CLASS_VAMPIRE, {3, 2, 4, 2, 1}},
        {"vampire gargoyle", CLASS_VAMPIRE, {3, 2, 4, 2, 1}},
        {"werewolf", CLASS_WEREWOLF, {4, 2, 3, 1, 2}},
        {"sorcerer", CLASS_SORCERER, {2, 2, 1, 4, 3}},
        {"monk", CLASS_MONK, {2, 3, 2, 1, 4}},
        {"dragon bronze", CLASS_DRAGON, {4, 1, 3, 2, 2}},
        {"highlander", CLASS_HIGHLANDER, {4, 2, 3, 1, 2}},
        {"ninja", CLASS_NINJA, {3, 4, 2, 2, 1}},
        {"drow", CLASS_DROW, {2, 4, 1, 3, 2}},
        {"elementalist", CLASS_ELEM, {2, 1, 2, 3, 4}},
        {"mage akashic", CLASS_MAGE, {1, 2, 2, 4, 3}}
    };
    CHAR_DATA ch;
    PC_DATA pc;
    size_t i;
    int stat, j;

    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        for (stat = 0; stat < 5; ++stat)
        {
            fixture(&ch, &pc);
            for (j = 0; j < 5; ++j)
                ch.stats[j] = cases[i].minimum[j];
            --ch.stats[stat];
            reject(&ch, cases[i].command, "requirements");
            free_string(ch.clan);
        }
        fixture(&ch, &pc);
        for (j = 0; j < 5; ++j)
            ch.stats[j] = cases[i].minimum[j];
        do_autoclass(&ch, cases[i].command);
        assert(ch.class == cases[i].class);
        assert(strstr(output, "You are now") != NULL);
        if (ch.class == CLASS_WEREWOLF)
        {
            assert(pc.rank == 1 && ch.vampgen == 6);
            assert(pc.tgift[0] == -1 && pc.tgift[1] == -1 && pc.tgift[2] == -1);
        }
        if (ch.class == CLASS_SORCERER)
            assert(ch.level == LEV_SOR && ch.vampgen == 4);
        if (ch.class == CLASS_MONK || ch.class == CLASS_NINJA)
            assert(ch.vampgen == 4);
        if (ch.class == CLASS_MONK)
            assert(strcmp(output, "You are now a #7Monk#n.\n\r") == 0);
        if (ch.class == CLASS_DRAGON)
            assert(ch.vampgen == 12);
        if (ch.class == CLASS_DROW)
            assert(ch.vampgen == 5);
        free_string(ch.clan);
    }
}

static void test_vampires(void)
{
    static const struct {
        char *command;
        const char *name;
        int disciplines[3];
        int extra;
    } cases[] = {
        {"VaMpIrE VeNtRuE", "Ventrue",
            {DISC_DOMINATE, DISC_FORTITUDE, DISC_PRESENCE}, -1},
        {"vampire nosferatu", "Nosferatu",
            {DISC_ANIMALISM, DISC_OBFUSCATE, DISC_POTENCE}, -1},
        {"vampire brujah", "Brujah",
            {DISC_CELERITY, DISC_POTENCE, DISC_PRESENCE}, -1},
        {"vampire assamite", "Assamite",
            {DISC_CELERITY, DISC_OBFUSCATE, DISC_QUIETUS}, DISC_QUIETUS},
        {"vampire gangrel", "Gangrel",
            {DISC_ANIMALISM, DISC_FORTITUDE, DISC_PROTEAN}, DISC_PROTEAN},
        {"vampire serpentsofthelight", "Serpents of the Light",
            {DISC_OBFUSCATE, DISC_PRESENCE, DISC_SERPENTIS}, DISC_SERPENTIS},
        {"vampire lasombra", "Lasombra",
            {DISC_DOMINATE, DISC_OBTENEBRATION, DISC_POTENCE}, DISC_OBTENEBRATION},
        {"vampire tzimisce", "Tzimisce",
            {DISC_AUSPEX, DISC_ANIMALISM, DISC_VICISSITUDE}, DISC_VICISSITUDE},
        {"vampire ravnos", "Ravnos",
            {DISC_FORTITUDE, DISC_ANIMALISM, DISC_CHIMERSTRY}, DISC_CHIMERSTRY},
        /* One clan per discipline: the newer clans, by name... */
        {"vampire ahrimanes", "Ahrimanes",
            {DISC_ANIMALISM, DISC_PRESENCE, DISC_PROTEAN}, DISC_PROTEAN},
        {"vampire malkavian", "Malkavian",
            {DISC_AUSPEX, DISC_DOMINATE, DISC_OBFUSCATE}, -1},
        {"vampire toreador", "Toreador",
            {DISC_CELERITY, DISC_AUSPEX, DISC_PRESENCE}, -1},
        {"vampire salubri", "Salubri",
            {DISC_FORTITUDE, DISC_AUSPEX, DISC_POTENCE}, -1},
        {"vampire giovanni", "Giovanni",
            {DISC_NECROMANCY, DISC_DOMINATE, DISC_POTENCE}, DISC_NECROMANCY},
        {"vampire daughters", "Daughters of Cacophony",
            {DISC_PRESENCE, DISC_AUSPEX, DISC_FORTITUDE}, -1},
        {"vampire tremere", "Tremere",
            {DISC_THAUMATURGY, DISC_AUSPEX, DISC_DOMINATE}, DISC_THAUMATURGY},
        /* ...and by main discipline. */
        {"vampire necromancy", "Giovanni",
            {DISC_NECROMANCY, DISC_DOMINATE, DISC_POTENCE}, DISC_NECROMANCY},
        {"vampire thaumaturgy", "Tremere",
            {DISC_THAUMATURGY, DISC_AUSPEX, DISC_DOMINATE}, DISC_THAUMATURGY},
        {"vampire dominate", "Ventrue",
            {DISC_DOMINATE, DISC_FORTITUDE, DISC_PRESENCE}, -1},
        {"vampire obfuscate", "Nosferatu",
            {DISC_ANIMALISM, DISC_OBFUSCATE, DISC_POTENCE}, -1},
        {"vampire potence", "Brujah",
            {DISC_CELERITY, DISC_POTENCE, DISC_PRESENCE}, -1},
        {"vampire quietus", "Assamite",
            {DISC_CELERITY, DISC_OBFUSCATE, DISC_QUIETUS}, DISC_QUIETUS},
        {"vampire protean", "Gangrel",
            {DISC_ANIMALISM, DISC_FORTITUDE, DISC_PROTEAN}, DISC_PROTEAN},
        {"vampire serpentis", "Serpents of the Light",
            {DISC_OBFUSCATE, DISC_PRESENCE, DISC_SERPENTIS}, DISC_SERPENTIS},
        {"vampire obtenebration", "Lasombra",
            {DISC_DOMINATE, DISC_OBTENEBRATION, DISC_POTENCE}, DISC_OBTENEBRATION},
        {"vampire vicissitude", "Tzimisce",
            {DISC_AUSPEX, DISC_ANIMALISM, DISC_VICISSITUDE}, DISC_VICISSITUDE},
        {"vampire chimerstry", "Ravnos",
            {DISC_FORTITUDE, DISC_ANIMALISM, DISC_CHIMERSTRY}, DISC_CHIMERSTRY},
        {"vampire animalism", "Ahrimanes",
            {DISC_ANIMALISM, DISC_PRESENCE, DISC_PROTEAN}, DISC_PROTEAN},
        {"vampire auspex", "Malkavian",
            {DISC_AUSPEX, DISC_DOMINATE, DISC_OBFUSCATE}, -1},
        {"vampire celerity", "Toreador",
            {DISC_CELERITY, DISC_AUSPEX, DISC_PRESENCE}, -1},
        {"vampire fortitude", "Salubri",
            {DISC_FORTITUDE, DISC_AUSPEX, DISC_POTENCE}, -1},
        {"vampire presence", "Daughters of Cacophony",
            {DISC_PRESENCE, DISC_AUSPEX, DISC_FORTITUDE}, -1}
    };
    static const int common[] = {
        DISC_ANIMALISM, DISC_AUSPEX, DISC_CELERITY, DISC_DOMINATE,
        DISC_FORTITUDE, DISC_OBFUSCATE, DISC_POTENCE, DISC_PRESENCE
    };
    CHAR_DATA ch;
    PC_DATA pc;
    size_t i, j;
    int disc;
    for (i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        fixture(&ch, &pc);
        /* An ordinary Vampire recipe must replace a stale variant marker. */
        pc.cland[0] = VAMPIRE_BUILD_GARGOYLE;
        do_autoclass(&ch, cases[i].command);
        assert(ch.class == CLASS_VAMPIRE && ch.vampgen == 9);
        assert(!IS_GARGOYLE(&ch) && strstr(output, "Gargoyle") == NULL);
        assert(pc.willpower[0] == 80 && pc.willpower[1] == 80);
        assert(ch.blood[BLOOD_POOL] == 300);
        check_clan(&ch, cases[i].name);
        for (j = 0; j < 3; ++j)
            assert(pc.cland[j] == cases[i].disciplines[j]);
        for (disc = 0; disc <= DISC_MAX; ++disc)
        {
            int expected = disc == cases[i].extra ? -1 : 0;
            for (j = 0; j < sizeof(common) / sizeof(common[0]); ++j)
                if (disc == common[j])
                    expected = -1;
            assert(pc.powers[disc] == expected);
        }
        free_string(ch.clan);
    }
}

static void test_werewolf_tribes(void)
{
    static const struct { char *command; long tribe; const char *name; } cases[] = {
        {"werewolf black furies", TRIBE_BLACK_FURIES, "Black Furies"},
        {"werewolf bonegnawers", TRIBE_BONE_GNAWERS, "Bone Gnawers"},
        {"werewolf children of gaia", TRIBE_CHILDREN_OF_GAIA, "Children of Gaia"},
        {"werewolf fianna", TRIBE_FIANNA, "Fianna"},
        {"werewolf get of fenris", TRIBE_GET_OF_FENRIS, "Get of Fenris"},
        {"werewolf glass walkers", TRIBE_GLASS_WALKERS, "Glass Walkers"},
        {"werewolf red talons", TRIBE_RED_TALONS, "Red Talons"},
        {"werewolf shadow", TRIBE_SHADOW_LORDS, "Shadow Lords"},
        {"werewolf silent striders", TRIBE_SILENT_STRIDERS, "Silent Striders"},
        {"WEREWOLF SILVER FANGS", TRIBE_SILVER_FANGS, "Silver Fangs"},
        {"werewolf stargazers", TRIBE_STARGAZERS, "Stargazers"},
        {"werewolf uktena", TRIBE_UKTENA, "Uktena"},
        {"werewolf wendigos", TRIBE_WENDIGOS, "Wendigos"}
    };
    CHAR_DATA ch;
    PC_DATA pc;
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        fixture(&ch, &pc);
        do_autoclass(&ch, cases[i].command);
        assert(ch.class == CLASS_WEREWOLF && pc.rank == 1 && ch.vampgen == 6);
        assert(pc.tgift[0] == -1 && pc.tgift[1] == -1 && pc.tgift[2] == cases[i].tribe);
        check_clan(&ch, cases[i].name);
        assert(strstr(output, "your tribe and clan") != NULL);
        free_string(ch.clan);
    }
    /* An unknown tribe changes nothing; no tribe keeps the old behaviour. */
    fixture(&ch, &pc);
    reject(&ch, "werewolf wolves", "Syntax:");
    free_string(ch.clan);
    fixture(&ch, &pc);
    reject(&ch, "werewolf ab", "Syntax:");
    free_string(ch.clan);
}

static void test_native_clans(void)
{
    static const struct { char *command; long class_id; long id; const char *name; } cases[] = {
        {"drow devir", CLASS_DROW, 3001, "House DeVir"},
        {"drow arabani", CLASS_DROW, 3002, "House Arabani"},
        {"drow azuviir", CLASS_DROW, 3003, "House Azuviir"},
        {"drow baenrae", CLASS_DROW, 3004, "House Baenrae"},
        {"drow oblodra", CLASS_DROW, 3005, "House Oblodra"},
        {"drow xorlarrin", CLASS_DROW, 3006, "House Xorlarrin"},
        {"ninja bishamon", CLASS_NINJA, 3101, "Bishamon"},
        {"ninja hotei", CLASS_NINJA, 3102, "Hotei"},
        {"ninja jurojin", CLASS_NINJA, 3103, "Jurojin"},
        {"ninja mudevi", CLASS_NINJA, 3104, "Mudevi"},
        {"ninja kotaro", CLASS_NINJA, 3105, "Kotaro"},
        {"monk shar", CLASS_MONK, 3201, "Shar"},
        {"monk marduk", CLASS_MONK, 3202, "Marduk"},
        {"monk heaven", CLASS_MONK, 3203, "Heaven"},
        {"sorcerer purple", CLASS_SORCERER, 3301, "Purple Order"},
        {"sorcerer red", CLASS_SORCERER, 3302, "Red Order"},
        {"sorcerer blue", CLASS_SORCERER, 3303, "Blue Order"},
        {"sorcerer green", CLASS_SORCERER, 3304, "Green Order"},
        {"sorcerer yellow", CLASS_SORCERER, 3305, "Yellow Order"},
        {"sorcerer black", CLASS_SORCERER, 3306, "Black Order"},
        {"elementalist fire", CLASS_ELEM, 3401, "Circle of Fire"},
        {"elementalist water", CLASS_ELEM, 3402, "Circle of Water"},
        {"elementalist earth", CLASS_ELEM, 3403, "Circle of Earth"},
        {"elementalist wind", CLASS_ELEM, 3404, "Circle of Wind"},
        {"elementalist sun", CLASS_ELEM, 3405, "Circle of the Sun"},
        {"elementalist moon", CLASS_ELEM, 3406, "Circle of the Moon"},
        {"elementalist time", CLASS_ELEM, 3407, "Circle of Time"},
        {"ELEMENTALIST INFINITY", CLASS_ELEM, 3408, "Circle of Infinity"}
    };
    CHAR_DATA ch;
    PC_DATA pc;
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i)
    {
        fixture(&ch, &pc);
        do_autoclass(&ch, cases[i].command);
        assert(ch.class == cases[i].class_id && pc.cland[1] == cases[i].id);
        check_clan(&ch, cases[i].name);
        assert(native_clan_of(&ch) != NULL && native_clan_of(&ch)->id == cases[i].id);
        if (ch.class == CLASS_NINJA) assert(!IS_NIGHTSTALKER(&ch) && pc.cland[0] == 0);
        free_string(ch.clan);
    }
    /* A plain choice has no native clan; a Nightstalker has none either. */
    static char *const plain[] = {"drow", "ninja", "monk", "sorcerer", "elementalist", "ninja nightstalker"};
    for (size_t i = 0; i < sizeof(plain) / sizeof(plain[0]); ++i)
    {
        fixture(&ch, &pc);
        do_autoclass(&ch, plain[i]);
        assert(ch.class != CLASS_NONE && pc.cland[1] == 0 && native_clan_of(&ch) == NULL);
        free_string(ch.clan);
    }
    /* Unknown clans, or another class's clan, change nothing. */
    static char *const bad[] = {"drow menzoberranzan", "ninja shar", "monk kotaro",
        "sorcerer white", "elementalist ice", "drow red"};
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); ++i)
    {
        fixture(&ch, &pc);
        reject(&ch, bad[i], "Syntax:");
        free_string(ch.clan);
    }
    assert(native_clan_lookup(CLASS_HIGHLANDER, "devir") == NULL);
}

static void test_gargoyle_acquisition(void)
{
    CHAR_DATA ch;
    PC_DATA pc;
    fixture(&ch, &pc);
    do_autoclass(&ch, "vampire gargoyle");
    assert(ch.class == CLASS_VAMPIRE && IS_GARGOYLE(&ch));
    assert(ch.vampgen == 9 && ch.blood[BLOOD_POOL] == 300);
    assert(pc.willpower[0] == 80 && pc.willpower[1] == 80);
    assert(pc.cland[0] == VAMPIRE_BUILD_GARGOYLE);
    assert(pc.cland[1] == -1 && pc.cland[2] == -1);
    assert(pc.powers[DISC_THAUMATURGY] == -1);
    assert(gargoyle_visceratika(&ch) == 0 && !gargoyle_statue(&ch));
    assert(ch.primal == 0);
    check_clan(&ch, "");
    assert(strstr(output, "You are now a Gargoyle.") != NULL);
    assert(strstr(output, "'discipline visceratika' (15 primal for rank 1)") != NULL);
    assert(strstr(output, "'stoneform on'. No free rank is granted.") != NULL);
    free_string(ch.clan);
}

static void test_mages_and_dragons(void)
{
    static const struct {
        char *command;
        const char *name;
        int sphere;
    } mages[] = {
        {"mage akashic", "Akashic Brotherhood", SPHERE_MIND},
        {"mage celestial", "Celestial Chorus", SPHERE_PRIME},
        {"mage ecstasy", "Cult of Ecstasy", SPHERE_TIME},
        {"mage dreamspeakers", "Dreamspeakers", SPHERE_SPIRIT},
        {"mage euthanatos", "Euthanatos", SPHERE_ENTROPY},
        {"mage hermes", "Order of Hermes", SPHERE_FORCES},
        {"mage ether", "Sons of Ether", SPHERE_MATTER},
        {"mage verbena", "Verbena", SPHERE_LIFE},
        {"mage virtual", "Virtual Adepts", SPHERE_CORRESPONDENCE},
        {"mage hollow", "Hollow Ones", -1}
    };
    static const struct {
        char *command;
        int color;
    } dragons[] = {
        {"dragon bronze", PURPLE_MAGIC}, {"dragon red", RED_MAGIC},
        {"dragon blue", BLUE_MAGIC}, {"dragon silver", GREEN_MAGIC},
        {"dragon gold", YELLOW_MAGIC}, {"dragon black", BLACK_MAGIC}
    };
    CHAR_DATA ch;
    PC_DATA pc;
    size_t i;
    for (i = 0; i < sizeof(mages) / sizeof(mages[0]); ++i)
    {
        fixture(&ch, &pc);
        do_autoclass(&ch, mages[i].command);
        assert(ch.class == CLASS_MAGE && ch.arete == 1);
        check_clan(&ch, mages[i].name);
        assert(pc.cland[0] == mages[i].sphere);
        assert(pc.cland[1] == -1 && pc.cland[2] == -1);
        free_string(ch.clan);
    }
    for (i = 0; i < sizeof(dragons) / sizeof(dragons[0]); ++i)
    {
        fixture(&ch, &pc);
        do_autoclass(&ch, dragons[i].command);
        assert(ch.class == CLASS_DRAGON && ch.vampgen == 12);
        assert(pc.dragcol == dragons[i].color);
        assert(duplicates == 1 && releases == 0);
        free_string(ch.clan);
    }
}

static void test_rejections(void)
{
    static char *invalid[] = {
        "", "unknown", "vampire", "vampire unknown", "vampire caitiff",
        "mage", "mage unknown", "dragon", "dragon unknown"
    };
    CHAR_DATA ch;
    PC_DATA pc;
    size_t i;
    for (i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i)
    {
        fixture(&ch, &pc);
        reject(&ch, invalid[i], "Syntax:");
        assert(strstr(output, "Caitiff") == NULL);
        free_string(ch.clan);
    }
    fixture(&ch, &pc);
    ch.level = LEV_AWA - 1;
    reject(&ch, "vampire ventrue", "5 mkills");
    free_string(ch.clan);

    fixture(&ch, &pc);
    ch.class = CLASS_MAGE;
    reject(&ch, "vampire ventrue", "already have a class");
    free_string(ch.clan);

    fixture(&ch, &pc);
    ch.act = ACT_IS_NPC;
    ch.pcdata = NULL;
    reject(&ch, "vampire ventrue", "");
    free_string(ch.clan);

    fixture(&ch, &pc);
    ch.pcdata = NULL;
    reject(&ch, "vampire ventrue", "player data is unavailable");
    free_string(ch.clan);
}

static void test_power_listings(void)
{
    CHAR_DATA ch = {0};
    PC_DATA pc = {0};
    ch.pcdata = &pc;
    ch.class = CLASS_WEREWOLF;
    output[0] = '\0';
    do_powers(&ch, "");
    assert(strstr(output, "Werewolf listing") && !strstr(output, "Huh?"));
    ch.class = CLASS_VAMPIRE;
    struct { int disc, rank; char *yes, *no; } cases[] = {
        {DISC_ANIMALISM, 4, "Beastwithin", " Fleshbond"},
        {DISC_CHIMERSTRY, 7, "Horrid", "Horridreality"},
        {DISC_VICISSITUDE, 1, "Malleable", "Changeling"},
        {DISC_PRESENCE, 7, "Empathy", "MaskEmpathy"},
        {DISC_DOMINATE, 3, "Possession", "Huh?"},
        {DISC_NECROMANCY, 1, "Spiriteyes", " Preserve"},
        {DISC_NECROMANCY, 2, "Preserve", " Spiritgate"},
        {DISC_NECROMANCY, 3, "Spiritgate", " Spiritguardian"},
        {DISC_NECROMANCY, 4, "Spiritguardian", " Zombie"},
        {DISC_NECROMANCY, 5, "Zombie", " Torment"},
        {DISC_OBFUSCATE, 6, "Shield", "Huh?"},
        {DISC_QUIETUS, 6, "Leech", "Huh?"},
        {DISC_POTENCE, 7, "Potence: Fist", "All your discipline powers are automatic"}
    };
    for (size_t i = 0; i < sizeof(cases)/sizeof(cases[0]); ++i)
    {
        memset(pc.powers, 0, sizeof(pc.powers));
        pc.powers[cases[i].disc] = cases[i].rank;
        output[0] = '\0';
        do_powers(&ch, "");
        assert(strstr(output, cases[i].yes) && !strstr(output, cases[i].no));
    }
}

int main(void)
{
    test_power_listings();
    test_prerequisites();
    test_vampires();
    test_werewolf_tribes();
    test_native_clans();
    test_gargoyle_acquisition();
    test_mages_and_dragons();
    test_rejections();
    assert(owned_string == NULL);
    puts("class acquisition regressions passed");
    return 0;
}
