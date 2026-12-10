/***************************************************************************
 *  Original Diku Mud copyright (C) 1990, 1991 by Sebastian Hammer,        *
 *  Michael Seifert, Hans Henrik St{rfeldt, Tom Madsen, and Katja Nyboe.   *
 *                                                                         *
 *  Merc Diku Mud improvments copyright (C) 1992, 1993 by Michael          *
 *  Chastain, Michael Quan, and Mitchell Tse.                              *
 *                                                                         *
 *  In order to use any part of this Merc Diku Mud, you must comply with   *
 *  both the original Diku license in 'license.doc' as well the Merc       *
 *  license in 'license.txt'.  In particular, you may not remove either of *
 *  these copyright notices.                                               *
 *                                                                         *
 *  Dystopia Mud improvements copyright (C) 2000, 2001 by Brian Graversen  *
 *                                                                         *
 *  Much time and thought has gone into this software and you are          *
 *  benefitting.  We hope that you share your changes too.  What goes      *
 *  around, comes around.                                                  *
 ***************************************************************************/

/*
 * In-game automap.
 *
 * The core idea comes from Dingo's automap snippet, with Jobo's Dystopia
 * extras.  This version is rewritten for Anathema:
 *
 *  - Rooms are placed by a breadth-first walk, so each nearby room appears
 *    once, at its shortest distance, and cannot be overwritten by a longer
 *    path.  Closed doors are walked through and drawn as '#'.
 *  - Every write is bounded; room text is never used as a format string.
 *  - Description wrapping counts only visible characters, so '#' colour
 *    codes neither break the layout nor get split between lines.
 *  - Output is plain ASCII (the old hills glyph was not).
 */

#include <sys/types.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "merc.h"

bool check_blind args( ( CHAR_DATA *ch ) );  /* act_info.c */

/* Grid size, in cells.  Rooms sit on even offsets from the centre and the
 * cells between them hold the exit lines. */
#define MAP_COLS        11  /* 'look' and 'map': two rooms each way      */
#define MAP_ROWS         9
#define MAP_BIG_COLS    25  /* 'map large': six rooms east and west,     */
#define MAP_BIG_ROWS    15  /*               three north and south       */
#define MAP_MAX_ROOMS   (((MAP_BIG_COLS + 1) / 2) * ((MAP_BIG_ROWS + 1) / 2))
#define MAP_LINE        77  /* text width of a whole line                */
#define MAP_OUT         (MAX_STRING_LENGTH * 3)

#define MAP_ON_GRID(x, y) ((x) >= 0 && (x) < cols && (y) >= 0 && (y) < rows)

typedef struct
{
    char glyph;
    ROOM_INDEX_DATA *room;
} MAP_CELL;

typedef struct
{
    char  *buf;
    size_t size;
    size_t used;
    bool   full;
} MAP_OUTPUT;

static const int map_dx[4] = { 0, 1, 0, -1 };
static const int map_dy[4] = { -1, 0, 1, 0 };

/* Glyph and colour for each sector type. */
static const struct { char glyph; const char *colour; } sector_glyph[SECT_MAX] =
{
    { 'O', "#7" },  /* inside       */
    { 'O', "#7" },  /* city         */
    { '"', "#G" },  /* field        */
    { '*', "#g" },  /* forest       */
    { '^', "#o" },  /* hills        */
    { '@', "#o" },  /* mountain     */
    { '=', "#L" },  /* water, swim  */
    { '=', "#4" },  /* water, deep  */
    { 'O', "#C" },  /* underwater   */
    { '~', "#C" },  /* air          */
    { '+', "#y" }   /* desert       */
};

/* ---------------------------------------------------------------- output */

static void map_put(MAP_OUTPUT *out, const char *text, size_t length)
{
    size_t room_left;

    if (out->full || out->size == 0) return;
    room_left = out->size - out->used - 1;
    if (length > room_left)
    {
        /* Leave room for a final reset and never end on a lone '#'. */
        size_t keep = room_left > 4 ? room_left - 4 : 0, hashes = 0;

        if (keep > length) keep = length;
        while (hashes < keep && text[keep - hashes - 1] == '#') hashes++;
        if (hashes % 2) keep--;
        memcpy(out->buf + out->used, text, keep);
        out->used += keep;
        if (out->size - out->used > 3)
        {
            memcpy(out->buf + out->used, "#n", 2);
            out->used += 2;
        }
        out->full = TRUE;
    }
    else
    {
        memcpy(out->buf + out->used, text, length);
        out->used += length;
    }
    out->buf[out->used] = '\0';
}

static void map_puts(MAP_OUTPUT *out, const char *text)
{
    map_put(out, text, strlen(text));
}

static void map_printf(MAP_OUTPUT *out, const char *format, ...)
{
    char line[MAX_STRING_LENGTH];
    va_list args;
    int length;

    va_start(args, format);
    length = vsnprintf(line, sizeof line, format, args);
    va_end(args);
    if (length < 0) return;
    if ((size_t)length >= sizeof line) length = (int)sizeof line - 1;
    map_put(out, line, (size_t)length);
}

/* ------------------------------------------------------------------ grid */

static bool map_sees_dark(CHAR_DATA *ch)
{
    return IS_BUI(ch) || effective_holylight(ch) || effective_nightsight(ch)
        || IS_ITEMAFF(ch, ITEMA_VISION);
}

static char room_glyph(ROOM_INDEX_DATA *room)
{
    if (room->sector_type < 0 || room->sector_type >= SECT_MAX) return 'O';
    return sector_glyph[room->sector_type].glyph;
}

/*
 * Breadth-first walk from the start room.  Each room is placed once, at the
 * first (shortest) position reached; a room that is already on the map, or
 * a cell that already holds another room, stops the walk in that direction.
 * Exit cells are still drawn so a reader can see the passage exists.
 */
/* Mark up/down exits in the cell north-east of a room.  That corner never
 * holds an exit line, and each corner belongs to exactly one room. */
static void map_vertical(MAP_CELL grid[MAP_BIG_ROWS][MAP_BIG_COLS], int cols, int rows,
                         ROOM_INDEX_DATA *room, int x, int y)
{
    bool up   = room->exit[DIR_UP]   != NULL && room->exit[DIR_UP]->to_room   != NULL;
    bool down = room->exit[DIR_DOWN] != NULL && room->exit[DIR_DOWN]->to_room != NULL;

    if (!MAP_ON_GRID(x + 1, y - 1) || (!up && !down)) return;
    grid[y - 1][x + 1].glyph = up && down ? 'B' : up ? 'u' : 'd';
}

static void map_build(MAP_CELL grid[MAP_BIG_ROWS][MAP_BIG_COLS], int cols, int rows,
                      ROOM_INDEX_DATA *start)
{
    struct { ROOM_INDEX_DATA *room; int x, y; } queue[MAP_MAX_ROOMS];
    int head = 0, tail = 0;

    memset(grid, 0, sizeof(MAP_CELL) * MAP_BIG_ROWS * MAP_BIG_COLS);
    for (int y = 0; y < rows; y++)
        for (int x = 0; x < cols; x++) grid[y][x].glyph = ' ';

    grid[rows / 2][cols / 2].room  = start;
    grid[rows / 2][cols / 2].glyph = room_glyph(start);
    map_vertical(grid, cols, rows, start, cols / 2, rows / 2);
    queue[tail].room = start; queue[tail].x = cols / 2; queue[tail].y = rows / 2; tail++;

    while (head < tail)
    {
        ROOM_INDEX_DATA *room = queue[head].room;
        int x = queue[head].x, y = queue[head].y;

        head++;
        for (int door = 0; door < 4; door++)
        {
            EXIT_DATA *pexit = room->exit[door];
            ROOM_INDEX_DATA *to;
            int ex = x + map_dx[door], ey = y + map_dy[door];
            int rx = ex + map_dx[door], ry = ey + map_dy[door];
            bool placed = FALSE;

            if (pexit == NULL || (to = pexit->to_room) == NULL) continue;
            if (!MAP_ON_GRID(ex, ey)) continue;

            if (grid[ey][ex].glyph == ' ' || grid[ey][ex].glyph == '|' || grid[ey][ex].glyph == '-')
            {
                if (IS_SET(pexit->exit_info, EX_CLOSED)) grid[ey][ex].glyph = '#';
                else if (grid[ey][ex].glyph == ' ') grid[ey][ex].glyph = (door % 2) ? '-' : '|';
            }

            if (!MAP_ON_GRID(rx, ry) || grid[ry][rx].room != NULL) continue;
            for (int n = 0; n < tail; n++)
                if (queue[n].room == to) { placed = TRUE; break; }
            if (placed || tail >= MAP_MAX_ROOMS) continue;

            grid[ry][rx].room  = to;
            grid[ry][rx].glyph = room_glyph(to);
            map_vertical(grid, cols, rows, to, rx, ry);
            queue[tail].room = to; queue[tail].x = rx; queue[tail].y = ry; tail++;
        }
    }
}

static void map_cell(MAP_OUTPUT *out, CHAR_DATA *ch, const MAP_CELL *cell, bool centre)
{
    char glyph[2] = { cell->glyph, '\0' };

    if (centre)                        { map_puts(out, "#RX#n"); return; }
    if (cell->room != NULL)
    {
        if (room_is_dark(cell->room) && !map_sees_dark(ch)) { map_puts(out, "#0?#n"); return; }
        if (cell->room->sector_type >= 0 && cell->room->sector_type < SECT_MAX)
            map_puts(out, sector_glyph[cell->room->sector_type].colour);
        map_puts(out, glyph);
        map_puts(out, "#n");
        return;
    }
    switch (cell->glyph)
    {
        case '#': map_puts(out, "#r##"); map_puts(out, "#n"); break;
        case '|':
        case '-': map_puts(out, "#o"); map_puts(out, glyph); map_puts(out, "#n"); break;
        case 'u':
        case 'd':
        case 'B': map_puts(out, "#c"); map_puts(out, glyph); map_puts(out, "#n"); break;
        default:  map_puts(out, " "); break;
    }
}

/* ------------------------------------------------------------- the text */

/* Copy a description with line breaks and runs of spaces folded to one. */
static void map_flatten(char *dest, size_t size, const char *src)
{
    size_t used = 0;
    bool space = TRUE;

    if (size == 0) return;
    for (; src != NULL && *src != '\0' && used + 1 < size; src++)
    {
        char c = (*src == '\n' || *src == '\r' || *src == '\t') ? ' ' : *src;

        if (c == ' ' && space) continue;
        space = (c == ' ');
        dest[used++] = c;
    }
    while (used > 0 && dest[used - 1] == ' ') used--;
    /* Never leave a dangling colour escape at a truncation point. */
    {
        size_t hashes = 0;
        while (hashes < used && dest[used - hashes - 1] == '#') hashes++;
        if (hashes % 2) used--;
    }
    dest[used] = '\0';
}

/*
 * Return how many bytes of text fit in 'width' visible columns, breaking at
 * a space where one exists.  Colour codes take no width and are never split.
 * *skip is set to the number of bytes after the line to step over (a space).
 */
static size_t map_line(const char *text, int width, size_t *skip, char *colour)
{
    size_t i = 0, last_space = 0;
    int shown = 0;
    bool have_space = FALSE;

    *skip = 0;
    while (text[i] != '\0')
    {
        size_t step = 1;
        int seen = 1;

        if (text[i] == '#' && text[i + 1] != '\0')
        {
            step = 2;
            if (text[i + 1] != '#' && text[i + 1] != '-' && text[i + 1] != '+') seen = 0;
        }
        if (shown + seen > width) break;
        if (text[i] == ' ') { last_space = i; have_space = TRUE; }
        if (seen == 0 && colour != NULL) *colour = text[i + 1];
        shown += seen;
        i += step;
    }
    if (text[i] == '\0') return i;
    if (text[i] == ' ') { *skip = 1; return i; }
    if (have_space && last_space > 0) { *skip = 1; return last_space; }
    return i == 0 ? 1 : i;  /* one unbreakable word: hard break */
}

/* Emit one line of description text, carrying its colour onto the next. */
static const char *map_text(MAP_OUTPUT *out, const char *text, int width, char *colour)
{
    size_t length, skip;
    char before = *colour;

    if (text == NULL || *text == '\0') return text;
    if (before != '\0' && before != 'n')
    {
        char code[3] = { '#', before, '\0' };
        map_puts(out, code);
    }
    length = map_line(text, width, &skip, colour);
    map_put(out, text, length);
    if (*colour != '\0' && *colour != 'n') map_puts(out, "#n");
    return text + length + skip;
}

/* ----------------------------------------------------------- exits line */

static void map_exits_line(MAP_OUTPUT *out, ROOM_INDEX_DATA *room)
{
    extern char * const dir_name[];
    bool found = FALSE;

    map_puts(out, "#r[#yExits#r:#y");
    for (int door = 0; door <= 5; door++)
    {
        EXIT_DATA *pexit = room->exit[door];

        if (pexit == NULL || pexit->to_room == NULL) continue;
        found = TRUE;
        if (IS_SET(pexit->exit_info, EX_CLOSED))
            map_printf(out, " #0(#C%s#0)#y", dir_name[door]);
        else
            map_printf(out, " %s", dir_name[door]);
    }
    map_puts(out, found ? "#r]#n" : " none#r]#n");
}

/* --------------------------------------------------------------- render */

static const char *const map_legend[] =
{
    "#RX#n you      #7O#n inside/city",
    "#G\"#n field    #g*#n forest",
    "#o^#n hills    #o@#n mountain",
    "#L=#n water    #C~#n air",
    "#y+#n desert   #0?#n too dark",
    "#o|-#n exit    #r###n closed door",
    "#cu#n/#cd#n up/down #cB#n both",
    NULL
};

static void map_frame(MAP_OUTPUT *out, int cols)
{
    char line[MAP_BIG_COLS + 3];

    line[0] = '+';
    memset(line + 1, '-', (size_t)cols);
    line[cols + 1] = '+';
    line[cols + 2] = '\0';
    map_puts(out, "#0");
    map_puts(out, line);
    map_puts(out, "#n");
}

static void map_render(CHAR_DATA *ch, ROOM_INDEX_DATA *room, const char *desc,
                       bool exits, bool legend, int cols, int rows, char *buf, size_t size)
{
    static MAP_CELL grid[MAP_BIG_ROWS][MAP_BIG_COLS];
    MAP_OUTPUT out;
    char text[MAX_STRING_LENGTH];
    const char *p = text;
    char colour = '\0';
    int key = 0, beside = MAP_LINE - (cols + 3);

    if (buf == NULL || size == 0) return;
    out.buf = buf; out.size = size; out.used = 0; out.full = FALSE;
    buf[0] = '\0';
    if (ch == NULL || room == NULL) return;

    map_flatten(text, sizeof text, desc);
    map_build(grid, cols, rows, room);

    map_frame(&out, cols);
    if (IS_BUI(ch))
        map_printf(&out, " #g%s  #l[#c%li#l]#n\n\r",
            room->name != NULL ? room->name : "Somewhere", (long)room->vnum);
    else
        map_printf(&out, " #g%s#n\n\r", room->name != NULL ? room->name : "Somewhere");

    for (int y = 0; y < rows; y++)
    {
        map_puts(&out, "#0|#n");
        for (int x = 0; x < cols; x++)
            map_cell(&out, ch, &grid[y][x], x == cols / 2 && y == rows / 2);
        map_puts(&out, "#0|#n");

        if (y == 0 && exits) { map_puts(&out, " "); map_exits_line(&out, room); }
        else if (legend)
        {
            if (map_legend[key] != NULL) { map_puts(&out, " "); map_puts(&out, map_legend[key++]); }
        }
        else if (*p != '\0') { map_puts(&out, " "); p = map_text(&out, p, beside, &colour); }
        map_puts(&out, "\n\r");
    }

    map_frame(&out, cols);
    if (!legend && *p != '\0') { map_puts(&out, " "); p = map_text(&out, p, beside, &colour); }
    map_puts(&out, "\n\r");

    while (!legend && p != NULL && *p != '\0' && !out.full)
    {
        p = map_text(&out, p, MAP_LINE, &colour);
        map_puts(&out, "\n\r");
    }
}

/*
 * Render the standard map for ch around room.  'desc' is printed beside and
 * then under the map (NULL for none); 'exits' puts the exit list on the
 * first row; 'legend' fills the rows beside the map with a key instead.
 */
void automap_render(CHAR_DATA *ch, ROOM_INDEX_DATA *room, const char *desc,
                    bool exits, bool legend, char *buf, size_t size)
{
    map_render(ch, room, desc, exits, legend, MAP_COLS, MAP_ROWS, buf, size);
}

/* 'map large': the wider map, with its key. */
void automap_render_large(CHAR_DATA *ch, ROOM_INDEX_DATA *room, char *buf, size_t size)
{
    map_render(ch, room, NULL, TRUE, TRUE, MAP_BIG_COLS, MAP_BIG_ROWS, buf, size);
}

/* Whether 'look' should draw the map in place of the room name and text. */
bool automap_wanted(CHAR_DATA *ch)
{
    return ch != NULL && !IS_NPC(ch) && ch->pcdata != NULL && ch->in_room != NULL
        && IS_SET(ch->act, PLR_AUTOMAP) && !IS_SET(ch->act, PLR_BRIEF)
        && !IS_AFFECTED(ch, AFF_SHADOWPLANE)
        && ch->in_room->vnum != ROOM_VNUM_IN_OBJECT;
}

/* The 'look' view: map, room name, exits and description in one block. */
void automap_show(CHAR_DATA *ch)
{
    static char buf[MAP_OUT];

    automap_render(ch, ch->in_room, ch->in_room->description,
        IS_SET(ch->act, PLR_AUTOEXIT), FALSE, buf, sizeof buf);
    send_to_char(buf, ch);
}

/* 'map': the map with its legend, whatever the automap setting. */
void do_map(CHAR_DATA *ch, char *argument)
{
    static char buf[MAP_OUT];

    if (ch == NULL || IS_NPC(ch) || ch->in_room == NULL) return;
    if (ch->position < POS_SLEEPING) { send_to_char("You can't see anything but stars!\n\r", ch); return; }
    if (ch->position == POS_SLEEPING) { send_to_char("You can't see anything, you're sleeping!\n\r", ch); return; }
    if (!check_blind(ch)) return;
    if (!IS_BUI(ch) && IS_EXTRA(ch, BLINDFOLDED)) { send_to_char("It is pitch black.....\n\r", ch); return; }
    if (room_is_dark(ch->in_room) && !map_sees_dark(ch))
    {
        send_to_char("It is too dark to make out your surroundings.\n\r", ch);
        return;
    }
    if (ch->in_room->vnum == ROOM_VNUM_IN_OBJECT)
    {
        send_to_char("There is nothing to map in here.\n\r", ch);
        return;
    }
    if (argument != NULL && argument[0] != '\0'
    &&  (!str_prefix(argument, "large") || !str_prefix(argument, "big")))
        automap_render_large(ch, ch->in_room, buf, sizeof buf);
    else if (argument != NULL && argument[0] != '\0')
    {
        send_to_char("Syntax: map\n\r        map large\n\r", ch);
        return;
    }
    else
        automap_render(ch, ch->in_room, NULL, TRUE, TRUE, buf, sizeof buf);
    send_to_char(buf, ch);
}

/* 'automap': toggle the map on 'look'. */
void do_automap(CHAR_DATA *ch, char *argument)
{
    (void)argument;
    if (IS_NPC(ch)) return;
    if (IS_SET(ch->act, PLR_AUTOMAP)) do_config(ch, "-automap");
    else do_config(ch, "+automap");
}
