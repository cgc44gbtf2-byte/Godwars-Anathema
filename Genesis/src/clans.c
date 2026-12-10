/* Shared class-clan governance. Class power/generation fields are not roles.
 * The registry is authoritative; player-file clan strings are reconciled
 * caches. One atomic registry update covers offline members and transfers.
 */
#define _DEFAULT_SOURCE
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "merc.h"
#include "atomic_save.h"
#include "class_factions.h"

#define CLAN_LIMIT 64
#define MEMBER_LIMIT 1024
#define INVITE_LIMIT 256
#define NAME_LIMIT 12
#define LABEL_LIMIT 25
#define CLAN_DIRECTORY "../clans"
#define MEMBER_ROLE 1
#define OFFICER_ROLE 2
#define LEADER_ROLE 3
#define CONTRACT_LIMIT 256
#define MERC_OFFER_LIMIT 64

struct clan_entry { long id, class_id; char label[LABEL_LIMIT + 1]; };
struct clan_member {
    long id, class_id, role, exiled, recruit_recipe;
    char name[NAME_LIMIT + 1];
};
/* A Highlander, Gargoyle or Nightstalker hired by another class's clan.
 * Separate from membership: a mercenary has no role, so contracts never grant clan authority. */
struct clan_contract { long id; char name[NAME_LIMIT + 1]; };
struct clan_registry {
    long next_id;
    struct clan_entry clans[CLAN_LIMIT];
    struct clan_member members[MEMBER_LIMIT];
    struct clan_contract contracts[CONTRACT_LIMIT];
};
struct merc_offer { long id; time_t created; char from[NAME_LIMIT + 1], to[NAME_LIMIT + 1]; };
static struct merc_offer merc_offers[MERC_OFFER_LIMIT];
struct clan_invite {
    long id, class_id, transfer, recruit_recipe;
    time_t created;
    char from[NAME_LIMIT + 1], to[NAME_LIMIT + 1];
};
static struct clan_registry registry;
static struct clan_invite invites[INVITE_LIMIT];
static bool loaded, healthy, uncertain;
static bool fresh_lock;
static int lock_fd = -1;
static dev_t lock_device;
static ino_t lock_directory;
static int write_registry(FILE *fp, void *context);

/* Stable native autoclass recipes. These are initial class builds, NOT copies
 * of a sponsor's earned training. Extend only with a corresponding live class
 * implementation; donor class IDs and unimplemented variants are not recipes.
 */
static const struct {
    long class_id;
    const char *command, *faction;
} recruit_recipes[] = {
    {CLASS_VAMPIRE, "vampire ventrue", "Ventrue"},
    {CLASS_VAMPIRE, "vampire nosferatu", "Nosferatu"},
    {CLASS_VAMPIRE, "vampire brujah", "Brujah"},
    {CLASS_VAMPIRE, "vampire assamite", "Assamite"},
    {CLASS_VAMPIRE, "vampire gangrel", "Gangrel"},
    {CLASS_VAMPIRE, "vampire serpentsofthelight", "Serpents of the Light"},
    {CLASS_VAMPIRE, "vampire lasombra", "Lasombra"},
    {CLASS_VAMPIRE, "vampire tzimisce", "Tzimisce"},
    {CLASS_VAMPIRE, "vampire ravnos", "Ravnos"},
    {CLASS_WEREWOLF, "werewolf", NULL},
    {CLASS_SORCERER, "sorcerer", NULL},
    {CLASS_MONK, "monk", NULL},
    {CLASS_DRAGON, "dragon bronze", NULL},
    {CLASS_DRAGON, "dragon red", NULL},
    {CLASS_DRAGON, "dragon blue", NULL},
    {CLASS_DRAGON, "dragon silver", NULL},
    {CLASS_DRAGON, "dragon gold", NULL},
    {CLASS_DRAGON, "dragon black", NULL},
    {CLASS_HIGHLANDER, "highlander", NULL},
    {CLASS_NINJA, "ninja", NULL},
    {CLASS_DROW, "drow", NULL},
    {CLASS_ELEM, "elementalist", NULL},
    {CLASS_MAGE, "mage akashic", "Akashic Brotherhood"},
    {CLASS_MAGE, "mage celestial", "Celestial Chorus"},
    {CLASS_MAGE, "mage ecstasy", "Cult of Ecstasy"},
    {CLASS_MAGE, "mage dreamspeakers", "Dreamspeakers"},
    {CLASS_MAGE, "mage euthanatos", "Euthanatos"},
    {CLASS_MAGE, "mage hermes", "Order of Hermes"},
    {CLASS_MAGE, "mage ether", "Sons of Ether"},
    {CLASS_MAGE, "mage verbena", "Verbena"},
    {CLASS_MAGE, "mage virtual", "Virtual Adepts"},
    {CLASS_MAGE, "mage hollow", "Hollow Ones"},
    {CLASS_NINJA, "ninja nightstalker", NULL},
    {CLASS_VAMPIRE, "vampire gargoyle", NULL},
    {CLASS_FAE, "fae fire", "Fire Court"},
    {CLASS_FAE, "fae ice", "Ice Court"},
    {CLASS_FAE, "fae lightning", "Lightning Court"},
    {CLASS_VAMPIRE, "vampire ahrimanes", "Ahrimanes"},
    {CLASS_VAMPIRE, "vampire malkavian", "Malkavian"},
    {CLASS_VAMPIRE, "vampire toreador", "Toreador"},
    {CLASS_VAMPIRE, "vampire salubri", "Salubri"},
    {CLASS_VAMPIRE, "vampire giovanni", "Giovanni"},
    {CLASS_VAMPIRE, "vampire daughters", "Daughters of Cacophony"},
    {CLASS_VAMPIRE, "vampire tremere", "Tremere"},
    {CLASS_WEREWOLF, "werewolf black furies", "Black Furies"},
    {CLASS_WEREWOLF, "werewolf bone gnawers", "Bone Gnawers"},
    {CLASS_WEREWOLF, "werewolf children of gaia", "Children of Gaia"},
    {CLASS_WEREWOLF, "werewolf fianna", "Fianna"},
    {CLASS_WEREWOLF, "werewolf get of fenris", "Get of Fenris"},
    {CLASS_WEREWOLF, "werewolf glass walkers", "Glass Walkers"},
    {CLASS_WEREWOLF, "werewolf red talons", "Red Talons"},
    {CLASS_WEREWOLF, "werewolf shadow lords", "Shadow Lords"},
    {CLASS_WEREWOLF, "werewolf silent striders", "Silent Striders"},
    {CLASS_WEREWOLF, "werewolf silver fangs", "Silver Fangs"},
    {CLASS_WEREWOLF, "werewolf stargazers", "Stargazers"},
    {CLASS_WEREWOLF, "werewolf uktena", "Uktena"},
    {CLASS_WEREWOLF, "werewolf wendigos", "Wendigos"},
    {CLASS_DROW, "drow devir", "House DeVir"},
    {CLASS_DROW, "drow arabani", "House Arabani"},
    {CLASS_DROW, "drow azuviir", "House Azuviir"},
    {CLASS_DROW, "drow baenrae", "House Baenrae"},
    {CLASS_DROW, "drow oblodra", "House Oblodra"},
    {CLASS_DROW, "drow xorlarrin", "House Xorlarrin"},
    {CLASS_NINJA, "ninja bishamon", "Bishamon"},
    {CLASS_NINJA, "ninja hotei", "Hotei"},
    {CLASS_NINJA, "ninja jurojin", "Jurojin"},
    {CLASS_NINJA, "ninja mudevi", "Mudevi"},
    {CLASS_NINJA, "ninja kotaro", "Kotaro"},
    {CLASS_MONK, "monk shar", "Shar"},
    {CLASS_MONK, "monk marduk", "Marduk"},
    {CLASS_MONK, "monk heaven", "Heaven"},
    {CLASS_SORCERER, "sorcerer purple", "Purple Order"},
    {CLASS_SORCERER, "sorcerer red", "Red Order"},
    {CLASS_SORCERER, "sorcerer blue", "Blue Order"},
    {CLASS_SORCERER, "sorcerer green", "Green Order"},
    {CLASS_SORCERER, "sorcerer yellow", "Yellow Order"},
    {CLASS_SORCERER, "sorcerer black", "Black Order"},
    {CLASS_ELEM, "elementalist fire", "Circle of Fire"},
    {CLASS_ELEM, "elementalist water", "Circle of Water"},
    {CLASS_ELEM, "elementalist earth", "Circle of Earth"},
    {CLASS_ELEM, "elementalist wind", "Circle of Wind"},
    {CLASS_ELEM, "elementalist sun", "Circle of the Sun"},
    {CLASS_ELEM, "elementalist moon", "Circle of the Moon"},
    {CLASS_ELEM, "elementalist time", "Circle of Time"},
    {CLASS_ELEM, "elementalist infinity", "Circle of Infinity"}
};

static long recipe_class(long recipe)
{
    return recipe > 0 && (unsigned long)recipe <=
        sizeof(recruit_recipes) / sizeof(recruit_recipes[0]) ?
        recruit_recipes[recipe - 1].class_id : CLASS_NONE;
}

/* Preview the real native initializer on private numeric state. The only
 * string changed by autoclass is clan, so it has its own owned copy. Existing
 * prerequisites and initial generation/level/branch choices remain native.
 */
static bool recruit_project(CHAR_DATA *ch, long recipe, bool apply)
{
    if (ch == NULL || IS_NPC(ch) || ch->pcdata == NULL ||
        ch->class != CLASS_NONE || ch->pcdata->hybrid_present ||
        ch->pcdata->player_load_failed || recipe_class(recipe) == CLASS_NONE)
        return FALSE;
    CHAR_DATA projected = *ch;
    PC_DATA player = *ch->pcdata;
    char command[80];
    projected.pcdata = &player;
    projected.desc = NULL;
    projected.clan = str_dup(ch->clan != NULL ? ch->clan : "");
    snprintf(command, sizeof(command), "%s", recruit_recipes[recipe - 1].command);
    do_autoclass(&projected, command);
    bool valid = projected.class == recipe_class(recipe);
    free_string(projected.clan);
    if (valid && apply) {
        *ch->pcdata = player;
        ch->class = projected.class;
        ch->vampgen = projected.vampgen;
        ch->level = projected.level;
        ch->arete = projected.arete;
    }
    return valid;
}

static bool supported(long id)
{
    switch (id) {
    case CLASS_VAMPIRE: case CLASS_WEREWOLF: case CLASS_SORCERER:
    case CLASS_DROW: case CLASS_HIGHLANDER: case CLASS_MAGE:
    case CLASS_DRAGON: case CLASS_NINJA: case CLASS_MONK: case CLASS_ELEM:
    case CLASS_FAE:
        return TRUE;
    default: return FALSE;
    }
}

static bool canonical_name(const char *src, char out[NAME_LIMIT + 1])
{
    size_t n;
    if (src == NULL || (n = strlen(src)) < 1 || n > NAME_LIMIT) return FALSE;
    for (size_t i = 0; i < n; ++i) {
        unsigned char c = src[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')))
            return FALSE;
        out[i] = i == 0 ? UPPER(c) : LOWER(c);
    }
    out[n] = '\0';
    return TRUE;
}

static bool valid_label(const char *s)
{
    size_t n = s == NULL ? 0 : strlen(s);
    if (n < 2 || n > LABEL_LIMIT || s[0] == ' ' || s[n-1] == ' ') return FALSE;
    for (size_t i = 0; i < n; ++i) {
        unsigned char c = s[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '\''))
            return FALSE;
        if (c == ' ' && i > 0 && s[i-1] == ' ') return FALSE;
    }
    return TRUE;
}

static int member_index(const struct clan_registry *r, const char *name)
{
    if (name == NULL || !*name) return -1;
    for (int i = 0; i < MEMBER_LIMIT; ++i)
        if (r->members[i].name[0] && !str_cmp(name, r->members[i].name)) return i;
    return -1;
}

static int clan_index(const struct clan_registry *r, long id)
{
    if (id <= 0) return -1;
    for (int i = 0; i < CLAN_LIMIT; ++i)
        if (r->clans[i].id == id) return i;
    return -1;
}

static bool valid_registry(const struct clan_registry *r)
{
    long highest = 0;
    char name[NAME_LIMIT + 1];
    if (r->next_id < 1) return FALSE;
    for (int i = 0; i < CLAN_LIMIT; ++i) {
        const struct clan_entry *c = &r->clans[i];
        int leaders = 0;
        if (!c->id) continue;
        if (c->id < 1 || !supported(c->class_id) || !valid_label(c->label))
            return FALSE;
        if (c->id > highest) highest = c->id;
        for (int j = i + 1; j < CLAN_LIMIT; ++j)
            if (r->clans[j].id && (r->clans[j].id == c->id ||
                (r->clans[j].class_id == c->class_id &&
                 !str_cmp(r->clans[j].label, c->label)))) return FALSE;
        for (int j = 0; j < MEMBER_LIMIT; ++j)
            if (r->members[j].id == c->id &&
                r->members[j].role == LEADER_ROLE) ++leaders;
        if (leaders != 1) return FALSE;
    }
    if (r->next_id <= highest) return FALSE;
    for (int i = 0; i < MEMBER_LIMIT; ++i) {
        const struct clan_member *m = &r->members[i];
        int c;
        if (!m->name[0]) continue;
        if (!canonical_name(m->name, name) || strcmp(name, m->name) ||
            !supported(m->class_id)) return FALSE;
        if (m->recruit_recipe != 0 && recipe_class(m->recruit_recipe) != m->class_id)
            return FALSE;
        if (m->id == 0) {
            if (m->role != 0) return FALSE; /* Persistent removal tombstone. */
            if (m->exiled != 0 && m->exiled != 1) return FALSE;
        } else {
            c = clan_index(r, m->id);
            if (c < 0 || r->clans[c].class_id != m->class_id ||
                m->role < MEMBER_ROLE || m->role > LEADER_ROLE ||
                m->exiled != 0) return FALSE;
        }
        for (int j = i + 1; j < MEMBER_LIMIT; ++j)
            if (r->members[j].name[0] &&
                !str_cmp(m->name, r->members[j].name)) return FALSE;
    }
    for (int i = 0; i < CONTRACT_LIMIT; ++i) {
        const struct clan_contract *k = &r->contracts[i];
        int c;
        if (!k->name[0]) { if (k->id) return FALSE; continue; }
        int m;
        if (!canonical_name(k->name, name) || strcmp(name, k->name) ||
            (c = clan_index(r, k->id)) < 0) return FALSE;
        for (m = 0; m < MEMBER_LIMIT; ++m)   /* a mercenary is never a member */
            if (r->members[m].id && !str_cmp(k->name, r->members[m].name)) return FALSE;
        for (int j = i + 1; j < CONTRACT_LIMIT; ++j)
            if (r->contracts[j].name[0] &&
                !str_cmp(k->name, r->contracts[j].name)) return FALSE;
    }
    return TRUE;
}

static int contract_index(const struct clan_registry *r, const char *name)
{
    if (name == NULL || !*name) return -1;
    for (int i = 0; i < CONTRACT_LIMIT; ++i)
        if (r->contracts[i].name[0] && !str_cmp(name, r->contracts[i].name)) return i;
    return -1;
}

static bool acquire_lock(int directory, const struct stat *ds)
{
    struct stat st, path;
    if (lock_fd >= 0) {
        return ds->st_dev == lock_device && ds->st_ino == lock_directory &&
            fstat(lock_fd, &st) == 0 &&
            fstatat(directory, "Lock", &path, AT_SYMLINK_NOFOLLOW) == 0 &&
            st.st_dev == path.st_dev && st.st_ino == path.st_ino;
    }
    lock_fd = openat(directory, "Lock",
                    O_RDWR | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    fresh_lock = lock_fd >= 0;
    if (lock_fd < 0 && errno == EEXIST)
        lock_fd = openat(directory, "Lock", O_RDWR | O_NOFOLLOW | O_CLOEXEC);
    if (lock_fd < 0) return FALSE;
    if (fstat(lock_fd, &st) != 0 || !S_ISREG(st.st_mode) ||
        st.st_uid != geteuid() || (st.st_mode & 0022) ||
        st.st_nlink != 1 || flock(lock_fd, LOCK_EX | LOCK_NB) != 0) {
        close(lock_fd); lock_fd = -1; return FALSE;
    }
    lock_device = ds->st_dev;
    lock_directory = ds->st_ino;
    return TRUE;
}

static int open_directory(bool create)
{
    int fd;
    struct stat st;
    if (create) {
        if (mkdir(CLAN_DIRECTORY, 0700) == 0) {
            int parent = open("..", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
            if (parent < 0) return -1;
            int result = fsync(parent), error = errno;
            close(parent);
            if (result != 0) { errno = error; return -1; }
        } else if (errno != EEXIST) return -1;
    }
    fd = open(CLAN_DIRECTORY, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) return -1;
    if (fstat(fd, &st) != 0 || st.st_uid != geteuid() ||
        (st.st_mode & 0022) || !acquire_lock(fd, &st)) {
        close(fd); errno = EACCES; return -1;
    }
    return fd;
}

static bool number(const char *s, long *value)
{
    char *end;
    if (s == NULL || !*s) return FALSE;
    for (const char *p = s; *p; ++p) if (*p < '0' || *p > '9') return FALSE;
    errno = 0;
    *value = strtol(s, &end, 10);
    return errno != ERANGE && *end == '\0';
}

static bool decode_label(const char *hex, char out[LABEL_LIMIT + 1])
{
    size_t n = strlen(hex);
    if (n == 0 || n % 2 || n > LABEL_LIMIT * 2) return FALSE;
    for (size_t i = 0; i < n; i += 2) {
        unsigned value = 0;
        for (int j = 0; j < 2; ++j) {
            char c = hex[i+j];
            if (c >= '0' && c <= '9') value = value * 16 + c - '0';
            else if (c >= 'a' && c <= 'f') value = value * 16 + c - 'a' + 10;
            else return FALSE;
        }
        if (value == 0) return FALSE;
        out[i/2] = (char)value;
    }
    out[n/2] = '\0';
    return valid_label(out);
}

void clan_registry_close(void)
{
    if (lock_fd >= 0) close(lock_fd);
    lock_fd = -1;
    loaded = healthy = uncertain = FALSE;
    fresh_lock = FALSE;
    memset(&registry, 0, sizeof(registry));
    memset(invites, 0, sizeof(invites));
    memset(merc_offers, 0, sizeof(merc_offers));
}

bool clan_load_registry(void)
{
    struct clan_registry candidate = {0};
    struct stat st;
    FILE *fp = NULL;
    int dir, fd, nc = 0, nm = 0, nk = 0, line_no = 0;
    long version = 0;
    bool ended = FALSE, good = TRUE;
    char line[256];
    loaded = TRUE; healthy = FALSE; uncertain = FALSE;
    memset(invites, 0, sizeof(invites));
    memset(merc_offers, 0, sizeof(merc_offers));
    candidate.next_id = 1;
    dir = open_directory(FALSE);
    if (dir < 0 && errno == ENOENT && lock_fd < 0) {
        registry = candidate; healthy = TRUE; return TRUE;
    }
    if (dir < 0) goto failed;
    fd = openat(dir, "Registry", O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    close(dir);
    if (fd < 0 && errno == ENOENT && fresh_lock) {
        struct atomic_save_error error;
        enum atomic_save_result result = atomic_save(CLAN_DIRECTORY, "Registry",
            write_registry, &candidate, &error);
        if (result == ATOMIC_SAVE_FAILED) goto failed;
        registry = candidate; healthy = TRUE; fresh_lock = FALSE;
        uncertain = result == ATOMIC_SAVE_UNCERTAIN;
        return TRUE;
    }
    if (fd < 0) goto failed;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode) || st.st_uid != geteuid() ||
        (st.st_mode & 0022) || st.st_nlink != 1 || st.st_size > 262144) {
        close(fd); goto failed;
    }
    fp = fdopen(fd, "r");
    if (fp == NULL) { close(fd); goto failed; }
    while (fgets(line, sizeof(line), fp) != NULL) {
        char *words[7], *save = NULL, *w;
        int n = 0;
        if (strchr(line, '\n') == NULL) { good = FALSE; break; }
        w = strtok_r(line, " \t\r\n", &save);
        while (w != NULL && n < 7) { words[n++] = w; w = strtok_r(NULL, " \t\r\n", &save); }
        if (n == 0) continue;
        if (ended || w != NULL) { good = FALSE; break; }
        if (line_no++ == 0) {
            if (n != 3 || strcmp(words[0], "AnathemaClans") ||
                !number(words[1], &version) || version < 1 || version > 4 ||
                !number(words[2], &candidate.next_id))
                { good = FALSE; break; }
        } else if (!strcmp(words[0], "C") && n == 4 && nc < CLAN_LIMIT) {
            struct clan_entry *c = &candidate.clans[nc++];
            if (!number(words[1], &c->id) || c->id < 1 ||
                !number(words[2], &c->class_id) || !decode_label(words[3], c->label))
                { good = FALSE; break; }
        } else if (!strcmp(words[0], "M") && n == (version >= 3 ? 7 : version == 2 ? 6 : 5) &&
                   nm < MEMBER_LIMIT) {
            struct clan_member *m = &candidate.members[nm++];
            if (!number(words[1], &m->id) || !number(words[2], &m->class_id) ||
                !number(words[3], &m->role) ||
                !canonical_name(words[4], m->name) || strcmp(words[4], m->name) ||
                (version >= 2 && !number(words[5], &m->exiled)) ||
                (version >= 3 && !number(words[6], &m->recruit_recipe)))
                { good = FALSE; break; }
        } else if (!strcmp(words[0], "H") && n == 3 && version >= 4 && nk < CONTRACT_LIMIT) {
            struct clan_contract *k = &candidate.contracts[nk++];
            if (!number(words[1], &k->id) || k->id < 1 ||
                !canonical_name(words[2], k->name) || strcmp(words[2], k->name))
                { good = FALSE; break; }
        } else if (!strcmp(words[0], "End") && n == 1) ended = TRUE;
        else { good = FALSE; break; }
    }
    if (ferror(fp)) good = FALSE;
    if (good && ended && valid_registry(&candidate)) {
        bool pending = FALSE;
        for (int i = 0; i < MEMBER_LIMIT; ++i)
            if (candidate.members[i].recruit_recipe) pending = TRUE;
        if (pending) {
            /* A process restart may follow an uncertain rename without a
             * machine reboot. Confirm both file and directory durability
             * before a read intent can grant a class to a saved player. */
            if (fsync(fileno(fp)) != 0) good = FALSE;
            int directory = open_directory(FALSE);
            if (directory < 0) good = FALSE;
            else {
                if (fsync(directory) != 0) good = FALSE;
                close(directory);
            }
        }
    }
    if (fclose(fp) != 0) good = FALSE;
    fp = NULL;
    if (!good || !ended || !valid_registry(&candidate)) goto failed;
    registry = candidate; healthy = TRUE; return TRUE;
failed:
    if (fp != NULL) fclose(fp);
    bug("Clan registry unavailable or invalid; governance disabled", 0);
    return FALSE;
}

static bool available(CHAR_DATA *ch, bool writing)
{
    if (!loaded) clan_load_registry();
    if (!healthy || (writing && uncertain)) {
        stc("Clan governance is unavailable; ask staff to check the registry.\n\r", ch);
        return FALSE;
    }
    return TRUE;
}

static bool session_ready(CHAR_DATA *ch)
{
    char name[NAME_LIMIT + 1];
    return ch != NULL && !IS_NPC(ch) && ch->pcdata != NULL &&
        ch->level >= LEV_AWA &&
        canonical_name(ch->name, name) && ch->desc != NULL &&
        ch->desc->original == NULL && ch->desc->connected == CON_PLAYING &&
        ch->position >= POS_STANDING && ch->in_room != NULL &&
        ch->fighting == NULL && ch->combat_pause == 0 && ch->wait == 0;
}

static bool player_ready(CHAR_DATA *ch)
{
    return session_ready(ch) && supported(ch->class);
}

void clan_sync_player(CHAR_DATA *ch)
{
    int m, c;
    const char *label;
    if (ch == NULL || IS_NPC(ch) || ch->pcdata == NULL ||
        (!supported(ch->class) && ch->class != CLASS_NONE))
        return;
    if (!loaded) clan_load_registry();
    if (!healthy) return; /* Never grant permissions from cached clan strings. */
    m = member_index(&registry, ch->name);
    if (m < 0) return;
    /* A durable accepted enrollment is a recovery intent, not merely a cached
     * clan label. Never repeat the initializer on an already-classed player.
     * An uncertain directory commit must be settled before granting a class.
     */
    if (registry.members[m].recruit_recipe && !uncertain) {
        if (ch->class == CLASS_NONE &&
            !recruit_project(ch, registry.members[m].recruit_recipe, TRUE)) {
            ch->pcdata->player_load_failed = 1;
            bug("Clan enrollment recovery could not initialize native class", 0);
            return;
        }
        if (ch->class != registry.members[m].class_id ||
            (ch->class == CLASS_VAMPIRE &&
             IS_GARGOYLE(ch) !=
             !strcmp(recruit_recipes[registry.members[m].recruit_recipe - 1].command,
                     "vampire gargoyle")) ||
            (ch->class == CLASS_NINJA &&
             IS_NIGHTSTALKER(ch) !=
             !strcmp(recruit_recipes[registry.members[m].recruit_recipe - 1].command,
                     "ninja nightstalker"))) {
            ch->pcdata->player_load_failed = 1;
            bug("Clan enrollment conflicts with saved class; review required", 0);
            return;
        }
    }
    if (registry.members[m].class_id != ch->class) return;
    c = clan_index(&registry, registry.members[m].id);
    label = c < 0 ? "" : registry.clans[c].label;
    if (ch->clan == NULL || strcmp(ch->clan, label)) {
        free_string(ch->clan);
        ch->clan = str_dup(label);
    }
}

static void sync_online(void)
{
    for (CHAR_DATA *p = char_list; p != NULL; p = p->next) clan_sync_player(p);
}

static int write_registry(FILE *fp, void *context)
{
    const struct clan_registry *r = context;
    static const char hex[] = "0123456789abcdef";
    int version = 1;
    for (int i = 0; i < MEMBER_LIMIT; ++i)
        if (r->members[i].name[0] && r->members[i].exiled) version = 2;
    for (int i = 0; i < MEMBER_LIMIT; ++i)
        if (r->members[i].name[0] && r->members[i].recruit_recipe) version = 3;
    for (int i = 0; i < CONTRACT_LIMIT; ++i)
        if (r->contracts[i].name[0]) version = 4;   /* only when contracts exist */
    fprintf(fp, "AnathemaClans %d %ld\n", version, r->next_id);
    for (int i = 0; i < CLAN_LIMIT; ++i) if (r->clans[i].id) {
        const struct clan_entry *c = &r->clans[i];
        fprintf(fp, "C %ld %ld ", c->id, c->class_id);
        for (const unsigned char *p = (const unsigned char *)c->label; *p; ++p) {
            fputc(hex[*p >> 4], fp); fputc(hex[*p & 15], fp);
        }
        fputc('\n', fp);
    }
    for (int i = 0; i < MEMBER_LIMIT; ++i) if (r->members[i].name[0]) {
        const struct clan_member *m = &r->members[i];
        fprintf(fp, "M %ld %ld %ld %s", m->id, m->class_id, m->role, m->name);
        if (version >= 2) fprintf(fp, " %ld", m->exiled);
        if (version >= 3) fprintf(fp, " %ld", m->recruit_recipe);
        fputc('\n', fp);
    }
    for (int i = 0; i < CONTRACT_LIMIT; ++i) if (r->contracts[i].name[0])
        fprintf(fp, "H %ld %s\n", r->contracts[i].id, r->contracts[i].name);
    return fprintf(fp, "End\n") < 0 || ferror(fp) ? -1 : 0;
}

static bool commit_registry(CHAR_DATA *ch, const struct clan_registry *next)
{
    struct atomic_save_error error;
    enum atomic_save_result result;
    int directory;
    if (!valid_registry(next)) {
        bug("Clan update rejected: invalid proposed registry", 0);
        stc("Clan update rejected; no changes saved.\n\r", ch); return FALSE;
    }
    directory = open_directory(TRUE);
    if (directory < 0) {
        stc("Clan update could not be saved; no changes applied.\n\r", ch);
        return FALSE;
    }
    close(directory);
    result = atomic_save(CLAN_DIRECTORY, "Registry", write_registry,
                         (void *)next, &error);
    if (result == ATOMIC_SAVE_FAILED) {
        bug("Clan registry save failed; previous state retained", 0);
        stc("Clan update could not be saved; no changes applied.\n\r", ch);
        return FALSE;
    }
    registry = *next;
    fresh_lock = FALSE;
    uncertain = result == ATOMIC_SAVE_UNCERTAIN;
    sync_online();
    if (uncertain) {
        bug("Clan registry visible but durability uncertain; writes frozen", 0);
        stc("Update visible, durability uncertain. Staff must use clanadmin retry.\n\r", ch);
    } else stc("Clan update saved.\n\r", ch);
    return TRUE;
}

bool clan_block_class_change(CHAR_DATA *ch)
{
    int m;
    if (ch == NULL || IS_NPC(ch)) return FALSE;
    if (!loaded) clan_load_registry();
    if (!healthy || uncertain) {
        stc("Class changes blocked while clan governance is unavailable.\n\r", ch);
        return TRUE;
    }
    m = member_index(&registry, ch->name);
    if (m >= 0 && registry.members[m].recruit_recipe) {
        stc("Complete class enrollment recovery with 'clan settle' first.\n\r", ch);
        return TRUE;
    }
    if (m >= 0 && registry.members[m].id != 0) {
        stc("Leave the managed clan first; leaders must transfer or disband it.\n\r", ch);
        return TRUE;
    }
    if (contract_index(&registry, ch->name) >= 0) {
        stc("Resign your mercenary contract first ('clan resign').\n\r", ch);
        return TRUE;
    }
    return FALSE;
}

bool clan_identity_reserved(const char *name)
{
    int m;
    if (!loaded) clan_load_registry();
    if (!healthy || uncertain) return TRUE;
    m = member_index(&registry, name);
    return (m >= 0 && (registry.members[m].id != 0 || registry.members[m].recruit_recipe)) ||
        contract_index(&registry, name) >= 0;
}

bool clan_block_name_change(CHAR_DATA *ch, const char *label)
{
    if (!loaded) clan_load_registry();
    if (!healthy || uncertain) return TRUE;
    if (member_index(&registry, ch->name) >= 0) return TRUE;
    for (int i = 0; i < CLAN_LIMIT; ++i)
        if (registry.clans[i].id && registry.clans[i].class_id == ch->class &&
            !str_cmp(registry.clans[i].label, label)) return TRUE;
    return FALSE;
}

static int active_member(const CHAR_DATA *ch)
{
    int m = member_index(&registry, ch->name);
    return m >= 0 && registry.members[m].id != 0 &&
        registry.members[m].class_id == ch->class ? m : -1;
}

/* The registry is the sole source of social/class-faction authority.  In
 * particular, generation, gift ranks, class power and cached clan/lord
 * strings do not confer a role. Read access is safe during an uncertain
 * commit: the visible registry is still authoritative; writes stay frozen.
 */
int clan_member_role(const CHAR_DATA *ch)
{
    int m;
    if (ch == NULL || IS_NPC(ch) || ch->pcdata == NULL ||
        ch->name == NULL || ch->pcdata->player_load_failed ||
        !supported(ch->class)) return 0;
    if (!loaded) clan_load_registry();
    if (!healthy || (m = active_member(ch)) < 0) return 0;
    return (int)registry.members[m].role;
}

const char *clan_leader_name(const CHAR_DATA *ch)
{
    int m;
    if (clan_member_role(ch) == 0 || (m = active_member(ch)) < 0) return NULL;
    for (int i = 0; i < MEMBER_LIMIT; ++i)
        if (registry.members[i].id == registry.members[m].id &&
            registry.members[i].role == LEADER_ROLE)
            return registry.members[i].name;
    return NULL;
}

static const char *role_name(long role)
{
    return role == LEADER_ROLE ? "Leader" : role == OFFICER_ROLE ? "Officer" : "Member";
}

const char *clan_affiliation(const CHAR_DATA *ch)
{
    int m, role;
    if (ch == NULL || IS_NPC(ch) || ch->pcdata == NULL ||
        ch->pcdata->player_load_failed) return "Unavailable";
    if (ch->class == CLASS_NONE) return "Unclassed";
    if (!supported(ch->class)) return "Unavailable";
    if (!loaded) clan_load_registry();
    if (!healthy) return "Unavailable";
    if ((role = clan_member_role(ch)) != 0) return role_name(role);
    m = member_index(&registry, ch->name);
    return m >= 0 && registry.members[m].class_id == ch->class &&
        registry.members[m].exiled ? "Exiled" : "Loner";
}

static bool together(CHAR_DATA *a, CHAR_DATA *b)
{
    const long planes = AFF_ETHEREAL | AFF_DEEPUMBRA | AFF_SHADOWPLANE;
    return player_ready(a) && player_ready(b) && a != b &&
        a->class == b->class && a->in_room == b->in_room &&
        (a->affected_by & planes) == (b->affected_by & planes) &&
        can_see(a, b) && can_see(b, a);
}

static bool recruit_together(CHAR_DATA *sponsor, CHAR_DATA *student)
{
    const long planes = AFF_ETHEREAL | AFF_DEEPUMBRA | AFF_SHADOWPLANE;
    return player_ready(sponsor) && session_ready(student) && sponsor != student &&
        !gargoyle_statue(sponsor) &&
        student->class == CLASS_NONE && !student->pcdata->hybrid_present &&
        !student->pcdata->player_load_failed &&
        (student->clan == NULL || !student->clan[0]) &&
        sponsor->in_room == student->in_room &&
        (sponsor->affected_by & planes) == (student->affected_by & planes) &&
        can_see(sponsor, student) && can_see(student, sponsor);
}

static long sponsor_recipe(CHAR_DATA *sponsor, int m)
{
    int c = clan_index(&registry, registry.members[m].id);
    if (c < 0) return 0;
    for (size_t i = 0; i < sizeof(recruit_recipes)/sizeof(recruit_recipes[0]); ++i) {
        if (recruit_recipes[i].class_id != sponsor->class) continue;
        CHAR_DATA preview = *sponsor;
        PC_DATA player = *sponsor->pcdata;
        preview.pcdata = &player;
        preview.class = CLASS_NONE;
        if (!recruit_project(&preview, (long)i + 1, TRUE)) continue;
        if (sponsor->class == CLASS_VAMPIRE &&
            memcmp(player.cland, sponsor->pcdata->cland, sizeof(player.cland))) continue;
        if (sponsor->class == CLASS_MAGE &&
            player.cland[0] != sponsor->pcdata->cland[0]) continue;
        if (sponsor->class == CLASS_DRAGON &&
            player.dragcol != sponsor->pcdata->dragcol) continue;
        if (sponsor->class == CLASS_NINJA &&
            IS_NIGHTSTALKER(&preview) != IS_NIGHTSTALKER(sponsor)) continue;
        /* Tribes, courts and native clans pass to the recruit. */
        if (sponsor->class == CLASS_WEREWOLF &&
            player.tgift[2] != sponsor->pcdata->tgift[2]) continue;
        if (sponsor->class == CLASS_FAE &&
            player.powers[FAE_CLAN] != fae_clan(sponsor)) continue;
        if ((sponsor->class == CLASS_DROW || sponsor->class == CLASS_NINJA ||
             sponsor->class == CLASS_MONK || sponsor->class == CLASS_SORCERER ||
             sponsor->class == CLASS_ELEM) &&
            native_clan_of(&preview) != native_clan_of(sponsor)) continue;
        return (long)i + 1;
    }
    return 0;
}

static bool settle_enrollment(CHAR_DATA *ch)
{
    int m = member_index(&registry, ch->name);
    if (m < 0 || !registry.members[m].recruit_recipe) {
        stc("No class enrollment recovery is pending.\n\r", ch);
        return TRUE;
    }
    if (!player_ready(ch) || uncertain || ch->pcdata->player_load_failed ||
        ch->class != registry.members[m].class_id ||
        (ch->class == CLASS_VAMPIRE &&
         IS_GARGOYLE(ch) !=
         !strcmp(recruit_recipes[registry.members[m].recruit_recipe - 1].command,
                 "vampire gargoyle")) ||
        (ch->class == CLASS_NINJA &&
         IS_NIGHTSTALKER(ch) !=
         !strcmp(recruit_recipes[registry.members[m].recruit_recipe - 1].command,
                 "ninja nightstalker"))) {
        stc("Class enrollment requires staff review or registry retry.\n\r", ch);
        return FALSE;
    }
    /* The replay intent is retired only after the initialized player file is
     * confirmed durable. If either write fails, the intent remains replayable
     * without ever granting a second class or resetting earned training.
     */
    if (!save_char_obj_checked(ch)) {
        stc("Enrollment recovery retained: player save was not confirmed. Use clan settle.\n\r", ch);
        return FALSE;
    }
    struct clan_registry next = registry;
    next.members[m].recruit_recipe = 0;
    return commit_registry(ch, &next);
}

static void offer_recruit(CHAR_DATA *ch, int m, const char *name)
{
    CHAR_DATA *student = get_char_room(ch, (char *)name);
    long recipe = sponsor_recipe(ch, m);
    int t, slot = -1, c = clan_index(&registry, registry.members[m].id);
    char who[NAME_LIMIT + 1], from[NAME_LIMIT + 1], buf[MAX_STRING_LENGTH];
    if (!recipe || !recruit_together(ch, student) ||
        !canonical_name(student->name, who) || !canonical_name(ch->name, from) ||
        !recruit_project(student, recipe, FALSE)) {
        stc("Recruitment needs a willing unclassed player here with native class prerequisites.\n\r"
            "Your native class build must identify a supported recruitment path.\n\r", ch);
        return;
    }
    t = member_index(&registry, who);
    if (t >= 0 && (registry.members[t].id || registry.members[t].recruit_recipe)) {
        stc("That player already has a clan or unresolved class enrollment.\n\r", ch);
        return;
    }
    for (int i = 0; i < INVITE_LIMIT; ++i) {
        if (!str_cmp(invites[i].to, who)) { slot = i; break; }
        if (slot < 0 && (invites[i].id == 0 || current_time < invites[i].created ||
            difftime(current_time, invites[i].created) > 120)) slot = i;
    }
    if (slot < 0) { stc("Too many pending clan offers; try later.\n\r", ch); return; }
    struct clan_invite *p = &invites[slot];
    memset(p, 0, sizeof(*p));
    p->id = registry.members[m].id;
    p->class_id = recipe_class(recipe);
    p->recruit_recipe = recipe;
    p->created = current_time;
    strcpy(p->from, from); strcpy(p->to, who);
    snprintf(buf, sizeof(buf),
        "%s offers class recruitment (%s) AND membership in %s as a Member.\n\r"
        "Accept both with 'clan accept %s' within 120 seconds, or 'clan decline'.\n\r",
        from, recruit_recipes[recipe - 1].command, registry.clans[c].label, from);
    stc(buf, student);
    stc("Named class-and-clan offer sent; no class or membership has changed.\n\r", ch);
}

static void accept_recruit(CHAR_DATA *ch, struct clan_invite *p)
{
    CHAR_DATA *sponsor = get_char_room(ch, p->from);
    int m = sponsor != NULL ? active_member(sponsor) : -1;
    int t = member_index(&registry, ch->name);
    if (current_time < p->created || difftime(current_time, p->created) > 120 ||
        p->transfer || recipe_class(p->recruit_recipe) != p->class_id ||
        !recruit_together(sponsor, ch) || m < 0 ||
        registry.members[m].id != p->id ||
        sponsor_recipe(sponsor, m) != p->recruit_recipe ||
        (t >= 0 && (registry.members[t].id || registry.members[t].recruit_recipe)) ||
        !recruit_project(ch, p->recruit_recipe, FALSE)) {
        stc("No valid class-and-clan offer. Ask for a new one.\n\r", ch);
        return;
    }
    struct clan_registry next = registry;
    if (t < 0) for (int i = 0; i < MEMBER_LIMIT; ++i)
        if (!next.members[i].name[0]) { t = i; break; }
    if (t < 0) { stc("Clan registry member capacity reached.\n\r", ch); return; }
    /* Save the eligible, still-unclassed state first. The following atomic
     * registry commit is the durable consent/recovery record for BOTH changes.
     */
    if (!save_char_obj_checked(ch)) {
        stc("Recruitment stopped: your existing player state could not be saved safely.\n\r", ch);
        return;
    }
    canonical_name(ch->name, next.members[t].name);
    next.members[t].id = p->id;
    next.members[t].class_id = p->class_id;
    next.members[t].role = MEMBER_ROLE;
    next.members[t].exiled = 0;
    next.members[t].recruit_recipe = p->recruit_recipe;
    if (!commit_registry(ch, &next)) return;
    p->id = 0;
    if (!uncertain) {
        clan_sync_player(ch);
        settle_enrollment(ch);
    }
    stc("Your named class-and-clan recruitment was accepted.\n\r", sponsor);
}

static void offer(CHAR_DATA *ch, int m, const char *name, bool transfer)
{
    CHAR_DATA *target = get_char_room(ch, (char *)name);
    int t, slot = -1, c = clan_index(&registry, registry.members[m].id);
    char who[NAME_LIMIT + 1], from[NAME_LIMIT + 1], buf[MAX_STRING_LENGTH];
    if (registry.members[m].role < (transfer ? LEADER_ROLE : OFFICER_ROLE) ||
        !together(ch, target) || !canonical_name(target->name, who) ||
        !canonical_name(ch->name, from)) {
        stc("You lack authority, or the eligible player is not here and available.\n\r", ch);
        return;
    }
    t = member_index(&registry, who);
    if (transfer ? (t < 0 || registry.members[t].id != registry.members[m].id ||
                   registry.members[t].class_id != ch->class) :
        ((t >= 0 && registry.members[t].id != 0) ||
         (target->clan != NULL && target->clan[0] &&
          str_cmp(target->clan, registry.clans[c].label)))) {
        stc("That player is not eligible for this offer.\n\r", ch); return;
    }
    for (int i = 0; i < INVITE_LIMIT; ++i) {
        if (!str_cmp(invites[i].to, who)) { slot = i; break; }
        if (slot < 0 && (invites[i].id == 0 ||
            current_time < invites[i].created ||
            difftime(current_time, invites[i].created) > 120)) slot = i;
    }
    if (slot < 0) { stc("Too many pending clan offers; try later.\n\r", ch); return; }
    struct clan_invite *p = &invites[slot];
    memset(p, 0, sizeof(*p));
    p->id = registry.members[m].id; p->class_id = ch->class;
    p->created = current_time; p->transfer = transfer;
    strcpy(p->from, from); strcpy(p->to, who);
    snprintf(buf, sizeof(buf), "%s offers %s in %s. Type 'clan accept %s' within 120 seconds.\n\r",
             from, transfer ? "leadership" : "membership", registry.clans[c].label, from);
    stc(buf, target);
    stc("Named clan offer sent; nothing changes until they accept.\n\r", ch);
}

static void accept_offer(CHAR_DATA *ch, const char *from)
{
    struct clan_registry next = registry;
    struct clan_invite *p = NULL;
    CHAR_DATA *leader;
    int m, t, c;
    for (int i = 0; i < INVITE_LIMIT; ++i)
        if (invites[i].id && !str_cmp(invites[i].to, ch->name) &&
            !str_cmp(invites[i].from, from)) { p = &invites[i]; break; }
    if (p != NULL && p->recruit_recipe) { accept_recruit(ch, p); return; }
    if (p == NULL || current_time < p->created ||
        difftime(current_time, p->created) > 120 ||
        p->class_id != ch->class || (c = clan_index(&registry, p->id)) < 0 ||
        (m = member_index(&registry, p->from)) < 0 ||
        registry.members[m].id != p->id ||
        registry.members[m].role < (p->transfer ? LEADER_ROLE : OFFICER_ROLE) ||
        (leader = get_char_room(ch, p->from)) == NULL || !together(ch, leader)) {
        stc("No valid offer from that player. Ask for a new one.\n\r", ch); return;
    }
    t = member_index(&registry, ch->name);
    if (p->transfer) {
        if (t < 0 || registry.members[t].id != p->id ||
            registry.members[t].class_id != ch->class || t == m) return;
        next.members[m].role = OFFICER_ROLE;
        next.members[t].role = LEADER_ROLE;
    } else {
        if ((t >= 0 && registry.members[t].id != 0) ||
            (ch->clan != NULL && ch->clan[0] &&
             str_cmp(ch->clan, registry.clans[c].label))) {
            stc("Leave your current clan before accepting.\n\r", ch); return;
        }
        if (contract_index(&registry, ch->name) >= 0) {
            stc("Resign your mercenary contract first ('clan resign').\n\r", ch); return;
        }
        if (t < 0) for (int i = 0; i < MEMBER_LIMIT; ++i)
            if (!next.members[i].name[0]) { t = i; break; }
        if (t < 0) { stc("Clan registry member capacity reached.\n\r", ch); return; }
        canonical_name(ch->name, next.members[t].name);
        next.members[t].id = p->id; next.members[t].class_id = ch->class;
        next.members[t].role = MEMBER_ROLE;
        next.members[t].exiled = 0;
    }
    if (commit_registry(ch, &next)) {
        p->id = 0;
        stc("Your named clan offer was accepted.\n\r", leader);
    }
}

static void disband(struct clan_registry *next, long id)
{
    int c = clan_index(next, id);
    if (c >= 0) memset(&next->clans[c], 0, sizeof(next->clans[c]));
    for (int i = 0; i < MEMBER_LIMIT; ++i) if (next->members[i].id == id) {
        next->members[i].id = 0; next->members[i].role = 0;
        next->members[i].exiled = 0;
    }
    for (int i = 0; i < CONTRACT_LIMIT; ++i) if (next->contracts[i].id == id)
        memset(&next->contracts[i], 0, sizeof(next->contracts[i]));
}

/* ----------------------------------------------------------- mercenaries */

/* Highlanders, Gargoyles and Nightstalkers sell their swords. */
static bool mercenary_kind(const CHAR_DATA *ch)
{
    return ch != NULL && !IS_NPC(ch) && ch->pcdata != NULL &&
        (ch->class == CLASS_HIGHLANDER || IS_GARGOYLE(ch) || IS_NIGHTSTALKER(ch));
}

static bool managed_member(const char *name)
{
    int t = member_index(&registry, name);
    return t >= 0 && registry.members[t].id != 0;
}

/* The clan label a mercenary is under contract to, or NULL. */
const char *clan_mercenary_employer(const CHAR_DATA *ch)
{
    int k, c;
    if (!mercenary_kind(ch)) return NULL;
    if (!loaded) clan_load_registry();
    if (!healthy || (k = contract_index(&registry, ch->name)) < 0 ||
        (c = clan_index(&registry, registry.contracts[k].id)) < 0) return NULL;
    return registry.clans[c].label;
}

static void hire_mercenary(CHAR_DATA *ch, int m, const char *name)
{
    CHAR_DATA *target = get_char_room(ch, (char *)name);
    int c = clan_index(&registry, registry.members[m].id), slot = -1;
    char who[NAME_LIMIT + 1], from[NAME_LIMIT + 1], buf[MAX_STRING_LENGTH];
    const long planes = AFF_ETHEREAL | AFF_DEEPUMBRA | AFF_SHADOWPLANE;

    if (registry.members[m].role < OFFICER_ROLE) {
        stc("Only clan leaders and officers can hire mercenaries.\n\r", ch); return;
    }
    if (c < 0) return;
    if (target != NULL && target != ch && !IS_NPC(target) &&
        target->class == registry.clans[c].class_id && mercenary_kind(target)) {
        stc("Clans invite their own class as members instead.\n\r", ch); return;
    }
    if (target == NULL || target == ch || !session_ready(target) ||
        !mercenary_kind(target) || target->pcdata->player_load_failed ||
        target->in_room != ch->in_room ||
        (target->affected_by & planes) != (ch->affected_by & planes) ||
        !can_see(ch, target) || !can_see(target, ch) ||
        !canonical_name(target->name, who) || !canonical_name(ch->name, from)) {
        stc("You can only hire an available Highlander, Gargoyle or Nightstalker standing here.\n\r", ch); return;
    }
    if (managed_member(who)) {
        stc("They already belong to a clan.\n\r", ch); return;
    }
    if (contract_index(&registry, who) >= 0) {
        stc("That mercenary is already under contract.\n\r", ch); return;
    }
    for (int i = 0; i < MERC_OFFER_LIMIT; ++i) {
        if (!str_cmp(merc_offers[i].to, who)) { slot = i; break; }
        if (slot < 0 && (merc_offers[i].id == 0 || current_time < merc_offers[i].created ||
            difftime(current_time, merc_offers[i].created) > 120)) slot = i;
    }
    if (slot < 0) { stc("Too many pending contracts; try later.\n\r", ch); return; }
    memset(&merc_offers[slot], 0, sizeof(merc_offers[slot]));
    merc_offers[slot].id = registry.members[m].id;
    merc_offers[slot].created = current_time;
    strcpy(merc_offers[slot].from, from); strcpy(merc_offers[slot].to, who);
    snprintf(buf, sizeof(buf), "%s offers you a mercenary contract with %s. "
             "Type 'clan sign %s' within 120 seconds.\n\r", from, registry.clans[c].label, from);
    stc(buf, target);
    stc("Contract offered; nothing changes until they sign.\n\r", ch);
}

static void sign_contract(CHAR_DATA *ch, const char *from)
{
    struct clan_registry next = registry;
    struct merc_offer *p = NULL;
    CHAR_DATA *hirer = NULL;
    int m, c = -1, k = -1;
    char who[NAME_LIMIT + 1], buf[MAX_STRING_LENGTH];

    for (int i = 0; i < MERC_OFFER_LIMIT; ++i)
        if (merc_offers[i].id && !str_cmp(merc_offers[i].to, ch->name) &&
            !str_cmp(merc_offers[i].from, from)) { p = &merc_offers[i]; break; }
    if (p == NULL || !mercenary_kind(ch) || current_time < p->created ||
        difftime(current_time, p->created) > 120 ||
        (c = clan_index(&registry, p->id)) < 0 ||
        registry.clans[c].class_id == ch->class || managed_member(ch->name) ||
        (m = member_index(&registry, p->from)) < 0 ||
        registry.members[m].id != p->id || registry.members[m].role < OFFICER_ROLE ||
        (hirer = get_char_room(ch, p->from)) == NULL || hirer == ch ||
        !canonical_name(ch->name, who)) {
        stc("No valid contract from that player. Ask for a new one.\n\r", ch); return;
    }
    if (contract_index(&registry, who) >= 0) {
        stc("You are already under contract; resign it first.\n\r", ch); return;
    }
    for (int i = 0; i < CONTRACT_LIMIT; ++i)
        if (!next.contracts[i].name[0]) { k = i; break; }
    if (k < 0) { stc("The clan registry has no room for more contracts.\n\r", ch); return; }
    next.contracts[k].id = p->id;
    strcpy(next.contracts[k].name, who);
    if (commit_registry(ch, &next)) {
        p->id = 0;
        snprintf(buf, sizeof(buf), "You are now a mercenary of %s.\n\r", registry.clans[c].label);
        stc(buf, ch);
        act("$n signs your mercenary contract.", ch, NULL, hirer, TO_VICT);
    }
}

static void end_contract(CHAR_DATA *ch, int m, const char *name)
{
    struct clan_registry next = registry;
    int k;
    if (m >= 0) {   /* a leader or officer dismisses, online or not */
        if (registry.members[m].role < OFFICER_ROLE ||
            (k = contract_index(&registry, name)) < 0 ||
            registry.contracts[k].id != registry.members[m].id) {
            stc("No mercenary of yours by that name.\n\r", ch); return;
        }
    } else if ((k = contract_index(&registry, ch->name)) < 0) {
        stc("You are not under contract.\n\r", ch); return;
    }
    memset(&next.contracts[k], 0, sizeof(next.contracts[k]));
    if (commit_registry(ch, &next))
        stc(m >= 0 ? "Contract ended.\n\r" : "You resign your mercenary contract.\n\r", ch);
}

void do_clan(CHAR_DATA *ch, char *argument)
{
    char action[MAX_INPUT_LENGTH], target[MAX_INPUT_LENGTH], extra[MAX_INPUT_LENGTH];
    char buf[MAX_STRING_LENGTH];
    int m, c, t;
    if (ch == NULL || IS_NPC(ch) || ch->pcdata == NULL) return;
    argument = one_argument(argument, action);
    argument = one_argument(argument, target);
    one_argument(argument, extra);
    if (!available(ch, FALSE)) return;
    clan_sync_player(ch);
    m = active_member(ch);
    if (!action[0] || !str_cmp(action, "info") || !str_cmp(action, "roster")) {
        if (m < 0) {
            snprintf(buf, sizeof(buf), "Clan affiliation: %s.\n\r", clan_affiliation(ch));
            stc(buf, ch);
            stc("No managed clan membership. Staff can create/adopt a class clan.\n\r", ch);
        } else {
            c = clan_index(&registry, registry.members[m].id);
            snprintf(buf, sizeof(buf), "Clan ID %ld: %s (class %ld); your role: %s.\n\r",
                     registry.clans[c].id, registry.clans[c].label, ch->class,
                     role_name(registry.members[m].role));
            stc(buf, ch);
            const char *faction_leader = clan_leader_name(ch);
            snprintf(buf, sizeof(buf), "Faction and clan leader: %s.\n\r",
                     faction_leader != NULL ? faction_leader : "Unavailable");
            stc(buf, ch);
            if (!str_cmp(action, "roster")) {
                long page = 1;
                int count = 0, shown = 0;
                if (extra[0] || (target[0] && (!number(target, &page) ||
                    page < 1 || page > (MEMBER_LIMIT + 19) / 20))) {
                    stc("Syntax: clan roster [page].\n\r", ch); return;
                }
                for (int i = 0; i < MEMBER_LIMIT; ++i)
                    if (registry.members[i].id == registry.members[m].id) ++count;
                if (page > (count + 19) / 20) {
                    stc("No such roster page.\n\r", ch); return;
                }
                snprintf(buf, sizeof(buf), "Roster page %ld of %d (%d registered members, including offline).\n\r",
                         page, (count + 19) / 20, count);
                stc(buf, ch);
                count = 0;
                for (int i = 0; i < MEMBER_LIMIT && shown < 20; ++i)
                    if (registry.members[i].id == registry.members[m].id &&
                        count++ >= (page - 1) * 20) {
                    snprintf(buf, sizeof(buf), "  %-12s %s\n\r",
                             registry.members[i].name, role_name(registry.members[i].role));
                    stc(buf, ch);
                    ++shown;
                }
            }
        }
        if (m >= 0) {
            size_t used = 0;
            buf[0] = '\0';
            for (int i = 0; i < CONTRACT_LIMIT; ++i)
                if (registry.contracts[i].name[0] &&
                    registry.contracts[i].id == registry.members[m].id &&
                    used + NAME_LIMIT + 20 < sizeof(buf))
                    used += (size_t)snprintf(buf + used, sizeof(buf) - used, "%s %s",
                        used ? "" : "Mercenaries:", registry.contracts[i].name);
            if (used) { snprintf(buf + used, sizeof(buf) - used, ".\n\r"); stc(buf, ch); }
        }
        if (clan_mercenary_employer(ch) != NULL) {
            snprintf(buf, sizeof(buf), "Mercenary contract: %s.\n\r", clan_mercenary_employer(ch));
            stc(buf, ch);
        }
        int record = member_index(&registry, ch->name);
        if (record >= 0 && registry.members[record].recruit_recipe)
            stc("Class enrollment recovery is pending: use 'clan settle'; staff retry if frozen.\n\r", ch);
        stc("Clan: info, roster [page], invite <player>, accept <inviter>, decline,\n\r"
            "recruit <unclassed player>, settle, promote/demote/kick <member>,\n\r"
            "transfer <member>, leave, disband confirm.\n\r"
            "Mercenaries: hire <player>, dismiss <player> (leaders and officers);\n\r"
            "Highlanders, Gargoyles and Nightstalkers: sign <hirer>, resign.\n\r", ch);
        return;
    }
    if (!session_ready(ch) || (!supported(ch->class) && ch->class != CLASS_NONE) ||
        !available(ch, TRUE)) {
        stc("Use your own awake, out-of-combat player session for clan changes.\n\r", ch);
        return;
    }
    if (extra[0]) { stc("Too many clan arguments.\n\r", ch); return; }
    if (!str_cmp(action, "settle") && !target[0]) { settle_enrollment(ch); return; }
    if (!str_cmp(action, "decline") && !target[0]) {
        for (int i = 0; i < INVITE_LIMIT; ++i)
            if (!str_cmp(invites[i].to, ch->name)) invites[i].id = 0;
        for (int i = 0; i < MERC_OFFER_LIMIT; ++i)
            if (!str_cmp(merc_offers[i].to, ch->name)) merc_offers[i].id = 0;
        stc("Pending clan offer declined.\n\r", ch); return;
    }
    if (!str_cmp(action, "accept") && target[0]) { accept_offer(ch, target); return; }
    if (!str_cmp(action, "sign") && target[0]) { sign_contract(ch, target); return; }
    if (!str_cmp(action, "resign") && !target[0]) { end_contract(ch, -1, NULL); return; }
    if (m < 0) { stc("You are not a registered clan member.\n\r", ch); return; }
    if (!str_cmp(action, "hire") && target[0]) { hire_mercenary(ch, m, target); return; }
    if (!str_cmp(action, "dismiss") && target[0]) { end_contract(ch, m, target); return; }
    if ((!str_cmp(action, "recruit") ||
         (!str_cmp(action, "embrace") && ch->class == CLASS_VAMPIRE) ||
         (!str_cmp(action, "teach") && ch->class == CLASS_MAGE)) && target[0]) {
        offer_recruit(ch, m, target); return;
    }
    if ((!str_cmp(action, "invite") || !str_cmp(action, "transfer")) && target[0]) {
        offer(ch, m, target, !str_cmp(action, "transfer")); return;
    }
    struct clan_registry next = registry;
    if (!str_cmp(action, "leave") && !target[0]) {
        if (registry.members[m].role == LEADER_ROLE) {
            stc("Transfer leadership or use 'clan disband confirm' first.\n\r", ch); return;
        }
        next.members[m].id = next.members[m].role = 0;
        next.members[m].exiled = 0;
    } else if (!str_cmp(action, "disband") && !str_cmp(target, "confirm")) {
        if (registry.members[m].role != LEADER_ROLE) {
            stc("Only the clan leader may disband it.\n\r", ch); return;
        }
        disband(&next, registry.members[m].id);
    } else if ((!str_cmp(action, "promote") || !str_cmp(action, "demote") ||
                !str_cmp(action, "kick")) && target[0]) {
        t = member_index(&registry, target);
        if (t < 0 || t == m || registry.members[t].id != registry.members[m].id ||
            registry.members[t].class_id != ch->class ||
            registry.members[m].role <= registry.members[t].role ||
            registry.members[m].role < OFFICER_ROLE) {
            stc("You may only manage lower-ranked members of your own clan.\n\r", ch); return;
        }
        if (!str_cmp(action, "kick")) {
            next.members[t].id = next.members[t].role = 0;
            next.members[t].exiled = 1;
        }
        else {
            if (registry.members[m].role != LEADER_ROLE) {
                stc("Only the leader appoints or removes officers.\n\r", ch); return;
            }
            next.members[t].role = !str_cmp(action, "promote") ? OFFICER_ROLE : MEMBER_ROLE;
        }
    } else {
        stc("Unknown/incomplete clan command. Type 'clan' for syntax.\n\r", ch); return;
    }
    commit_registry(ch, &next);
}

void clan_legacy(CHAR_DATA *ch, const char *action, char *argument)
{
    char target[MAX_INPUT_LENGTH], extra[MAX_INPUT_LENGTH], command[MAX_INPUT_LENGTH * 2];
    argument = one_argument(argument, target);
    one_argument(argument, extra);
    if (!target[0] || extra[0]) { stc("Specify one clan target.\n\r", ch); return; }
    snprintf(command, sizeof(command), "%s %s", action, target);
    do_clan(ch, command);
}

void do_clanadmin(CHAR_DATA *ch, char *argument)
{
    char action[MAX_INPUT_LENGTH], who[MAX_INPUT_LENGTH], rest[MAX_INPUT_LENGTH];
    char name[NAME_LIMIT + 1], buf[MAX_STRING_LENGTH];
    int m, c = -1;
    long id;
    CHAR_DATA *leader;
    if (ch == NULL || IS_NPC(ch) || ch->pcdata == NULL || ch->desc == NULL ||
        ch->desc->original != NULL || ch->desc->connected != CON_PLAYING ||
        get_trust(ch) < LEV_IMM) return;
    argument = one_argument(argument, action);
    if (!available(ch, FALSE)) return;
    if (!str_cmp(action, "retry") && argument[0] == '\0') {
        commit_registry(ch, &registry); return;
    }
    if (!str_cmp(action, "list") && argument[0] == '\0') {
        for (int i = 0; i < CLAN_LIMIT; ++i) if (registry.clans[i].id) {
            snprintf(buf, sizeof(buf), "ID %ld class %ld: %s\n\r",
                     registry.clans[i].id, registry.clans[i].class_id, registry.clans[i].label);
            stc(buf, ch);
        }
        return;
    }
    if (!available(ch, TRUE)) return;
    argument = one_argument(argument, who);
    if (!str_cmp(action, "disband")) {
        argument = one_argument(argument, rest);
        if (!number(who, &id) || clan_index(&registry, id) < 0 ||
            str_cmp(rest, "confirm") || argument[0]) {
            stc("Syntax: clanadmin disband <id> confirm.\n\r", ch); return;
        }
        struct clan_registry next = registry;
        disband(&next, id); commit_registry(ch, &next); return;
    }
    if (str_cmp(action, "create") || !valid_label(argument) ||
        (leader = get_char_world(ch, who)) == NULL || !player_ready(leader) ||
        !canonical_name(leader->name, name)) {
        stc("Syntax: clanadmin create <online-leader> <2-25 character clan name>.\n\r", ch);
        return;
    }
    if ((leader->clan != NULL && leader->clan[0] && str_cmp(leader->clan, argument)) ||
        ((m = member_index(&registry, name)) >= 0 && registry.members[m].id != 0)) {
        stc("Adopt their existing clan name, or have them leave their clan first.\n\r", ch);
        return;
    }
    for (int i = 0; i < CLAN_LIMIT; ++i) {
        if (registry.clans[i].id && registry.clans[i].class_id == leader->class &&
            !str_cmp(registry.clans[i].label, argument)) {
            stc("That class clan already exists.\n\r", ch); return;
        }
        if (c < 0 && registry.clans[i].id == 0) c = i;
    }
    struct clan_registry next = registry;
    if (m < 0) for (int i = 0; i < MEMBER_LIMIT; ++i)
        if (!next.members[i].name[0]) { m = i; break; }
    if (m < 0 || c < 0 || next.next_id == LONG_MAX) {
        stc("Clan registry capacity reached.\n\r", ch); return;
    }
    next.clans[c].id = next.next_id++;
    next.clans[c].class_id = leader->class;
    strcpy(next.clans[c].label, argument);
    strcpy(next.members[m].name, name);
    next.members[m].id = next.clans[c].id;
    next.members[m].class_id = leader->class;
    next.members[m].role = LEADER_ROLE;
    next.members[m].exiled = 0;
    commit_registry(ch, &next);
}
