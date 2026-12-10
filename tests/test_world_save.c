#define _POSIX_C_SOURCE 200809L
/* Whole-world OLC round trip: boot the shipped world, save every area the way
 * "asave world" does, boot the saved files and compare everything the game
 * loaded; then save again and require byte-identical files. Each boot runs in
 * its own child process because boot_db runs once per process. */
#include <assert.h>
#include <dirent.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include "merc.h"

void do_asave(CHAR_DATA *ch, char *argument);

static uint64_t mix(uint64_t h, const void *data, size_t n)
{
    const unsigned char *p = data;
    for (size_t i = 0; i < n; i++) { h ^= p[i]; h *= 1099511628211ULL; }
    return h;
}
static uint64_t num(uint64_t h, long v) { return mix(h, &v, sizeof v); }
static uint64_t str(uint64_t h, const char *s) { return mix(h, s ? s : "", strlen(s ? s : "") + 1); }

static uint64_t extras(uint64_t h, EXTRA_DESCR_DATA *ed)
{
    for (; ed; ed = ed->next) { h = str(h, ed->keyword); h = str(h, ed->description); }
    return h;
}

/* Order-independent across prototypes (load order differs), order-dependent
 * within each prototype's lists (trigger and description order matter). */
static uint64_t world_digest(long *counts)
{
    uint64_t total = 0;
    for (int b = 0; b < MAX_KEY_HASH; b++)
    {
        for (MOB_INDEX_DATA *m = mob_index_hash[b]; m; m = m->next, counts[0]++)
        {
            uint64_t h = num(14695981039346656037ULL, m->vnum);
            h = str(h, m->area->name); h = str(h, m->player_name); h = str(h, m->short_descr);
            h = str(h, m->long_descr); h = str(h, m->description);
            h = num(h, m->act); h = num(h, m->affected_by); h = num(h, m->level); h = num(h, m->sex);
            h = str(h, m->spec_fun ? m->spec_name : "");
            if (m->pShop)
            {
                for (int t = 0; t < MAX_TRADE; t++) h = num(h, m->pShop->buy_type[t]);
                h = num(h, m->pShop->profit_buy); h = num(h, m->pShop->profit_sell);
                h = num(h, m->pShop->open_hour); h = num(h, m->pShop->close_hour);
            }
            total += h;
        }
        for (OBJ_INDEX_DATA *o = obj_index_hash[b]; o; o = o->next, counts[1]++)
        {
            uint64_t h = num(14695981039346656037ULL, o->vnum);
            h = str(h, o->area->name); h = str(h, o->name); h = str(h, o->short_descr);
            h = str(h, o->description);
            h = num(h, o->item_type); h = num(h, o->extra_flags); h = num(h, o->wear_flags);
            for (int v = 0; v < 4; v++) h = num(h, o->value[v]);
            h = num(h, o->weight); h = num(h, o->cost);
            for (AFFECT_DATA *a = o->affected; a; a = a->next) { h = num(h, a->location); h = num(h, a->modifier); }
            h = extras(h, o->extra_descr);
            h = num(h, o->spectype); h = num(h, o->specpower);
            if (o->spectype > 0)
            {
                h = str(h, o->chpoweron); h = str(h, o->chpoweroff); h = str(h, o->chpoweruse);
                h = str(h, o->victpoweron); h = str(h, o->victpoweroff); h = str(h, o->victpoweruse);
            }
            total += h;
        }
        for (ROOM_INDEX_DATA *r = room_index_hash[b]; r; r = r->next, counts[2]++)
        {
            uint64_t h = num(14695981039346656037ULL, r->vnum);
            h = str(h, r->area->name); h = str(h, r->name); h = str(h, r->description);
            h = num(h, r->room_flags); h = num(h, r->sector_type);
            h = extras(h, r->extra_descr);
            for (int d = 0; d < MAX_DIR; d++)
            {
                EXIT_DATA *e = r->exit[d];
                if (!e || !e->to_room) continue;
                h = num(h, d); h = num(h, e->to_room->vnum); h = num(h, e->key);
                h = num(h, e->rs_flags); h = str(h, e->keyword); h = str(h, e->description);
            }
            for (ROOMTEXT_DATA *t = r->roomtext; t; t = t->next)
            {
                h = str(h, t->input); h = str(h, t->output); h = str(h, t->choutput);
                h = str(h, t->name); h = num(h, t->type); h = num(h, t->power); h = num(h, t->mob);
            }
            if (r->trap)
            {
                TRAP_DATA *t = r->trap;
                h = str(h, t->charmess); h = str(h, t->roommess); h = str(h, t->dammess);
                h = num(h, t->trapbits); h = num(h, t->diff); h = num(h, t->lodam); h = num(h, t->hidam);
                h = num(h, t->numhits); h = num(h, t->spellsn); h = num(h, t->movevnum); h = num(h, t->summonvnum);
            }
            total += h;
        }
    }
    uint64_t areas = 14695981039346656037ULL;
    for (AREA_DATA *a = area_first; a; a = a->next, counts[3]++)
    {
        areas = str(areas, a->name); areas = num(areas, a->lvnum); areas = num(areas, a->uvnum);
        for (RESET_DATA *r = a->reset_first; r; r = r->next)
        {
            if (r->command == 'D') continue;
            areas = num(areas, r->command); areas = num(areas, r->arg1);
            areas = num(areas, r->command == 'M' || r->command == 'R' ? r->arg2 : 0);
            areas = num(areas, r->command == 'G' ? 0 : r->arg3);
        }
    }
    return total ^ areas;
}

/* Boot the world in 'dir', report its digest on 'out', then save every area. */
static void boot_and_save(const char *dir, int out)
{
    assert(chdir(dir) == 0);
    current_time = time(NULL);
    fpReserve = fopen(NULL_FILE, "r");
    assert(fpReserve);
    boot_db();
    long counts[4] = {0};
    uint64_t digest = world_digest(counts);
    char line[256];
    int n = snprintf(line, sizeof line, "%016llx %ld %ld %ld %ld\n",
                     (unsigned long long)digest, counts[0], counts[1], counts[2], counts[3]);
    assert(write(out, line, (size_t)n) == n);
    do_asave(NULL, "");
    _exit(0);
}

static void run_child(const char *dir, char *result, size_t size)
{
    int pipefd[2];
    assert(pipe(pipefd) == 0);
    pid_t pid = fork();
    assert(pid >= 0);
    if (pid == 0) { close(pipefd[0]); boot_and_save(dir, pipefd[1]); }
    close(pipefd[1]);
    ssize_t got = read(pipefd[0], result, size - 1);
    assert(got > 0);
    result[got] = '\0';
    close(pipefd[0]);
    int status;
    assert(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0);
}

static char *slurp(const char *path, size_t *size)
{
    FILE *fp = fopen(path, "rb");
    assert(fp);
    assert(fseek(fp, 0, SEEK_END) == 0);
    long n = ftell(fp);
    assert(n >= 0 && fseek(fp, 0, SEEK_SET) == 0);
    char *data = malloc((size_t)n + 1);
    assert(data && fread(data, 1, (size_t)n, fp) == (size_t)n);
    fclose(fp);
    data[n] = '\0';
    *size = (size_t)n;
    return data;
}

static void copy_file(const char *from, const char *to)
{
    size_t n;
    char *data = slurp(from, &n);
    FILE *fp = fopen(to, "wb");
    assert(fp && fwrite(data, 1, n, fp) == n && fclose(fp) == 0);
    free(data);
}

int main(void)
{
    char cwd[2048], path[8192], copy[8192], name[256];
    char scratch[] = "/tmp/anathema-world-save-XXXXXX";
    const char *dirs[] = {"area", "player", "backup", "notes", "log", "clans", "saved"};
    assert(getcwd(cwd, sizeof cwd) && mkdtemp(scratch));
    for (size_t i = 0; i < sizeof dirs / sizeof *dirs; i++)
    {
        snprintf(path, sizeof path, "%s/%s", scratch, dirs[i]);
        assert(mkdir(path, 0700) == 0);
    }

    /* Stage the shipped world. */
    snprintf(path, sizeof path, "%s/Genesis/area/area.lst", cwd);
    snprintf(copy, sizeof copy, "%s/area/area.lst", scratch);
    copy_file(path, copy);
    FILE *list = fopen(path, "r");
    assert(list);
    while (fscanf(list, "%255s", name) == 1 && strcmp(name, "$"))
    {
        snprintf(path, sizeof path, "%s/Genesis/area/%s", cwd, name);
        snprintf(copy, sizeof copy, "%s/area/%s", scratch, name);
        copy_file(path, copy);
    }
    fclose(list);

    /* Boot 1 reads the shipped files and saves them in place. */
    char first[256], second[256];
    snprintf(path, sizeof path, "%s/area", scratch);
    run_child(path, first, sizeof first);

    /* Keep the first save, then boot 2 reads it and saves again. */
    DIR *directory = opendir(path);
    assert(directory);
    struct dirent *entry;
    long files = 0;
    while ((entry = readdir(directory)))
    {
        size_t len = strlen(entry->d_name);
        if (len < 5 || (strcmp(entry->d_name + len - 4, ".are") && strcmp(entry->d_name, "area.lst")))
            continue;
        char from[8192];
        snprintf(from, sizeof from, "%.4000s/%.200s", path, entry->d_name);
        snprintf(copy, sizeof copy, "%s/saved/%s", scratch, entry->d_name);
        copy_file(from, copy);
        files++;
    }
    closedir(directory);
    run_child(path, second, sizeof second);

    if (strcmp(first, second) != 0)
    {
        fprintf(stderr, "world changed across save/load:\n  shipped %s  saved   %s", first, second);
        return 1;
    }

    /* Saving what was loaded from a save changes no byte. */
    long compared = 0;
    snprintf(copy, sizeof copy, "%s/saved", scratch);
    directory = opendir(copy);
    assert(directory);
    while ((entry = readdir(directory)))
    {
        if (entry->d_name[0] == '.') continue;
        char a[8192], b[8192];
        size_t na, nb;
        snprintf(a, sizeof a, "%s/saved/%s", scratch, entry->d_name);
        snprintf(b, sizeof b, "%s/area/%s", scratch, entry->d_name);
        char *da = slurp(a, &na), *db = slurp(b, &nb);
        if (na != nb || memcmp(da, db, na) != 0)
        {
            fprintf(stderr, "second save differs: %s\n", entry->d_name);
            return 1;
        }
        free(da); free(db);
        compared++;
    }
    closedir(directory);
    assert(compared == files && files > 10);

    printf("world save: %ld files; digest %.16s identical after save/load; resave byte-identical\n",
           files, first);
    snprintf(path, sizeof path, "rm -rf %s", scratch);
    assert(system(path) == 0);
    return 0;
}
