/* In-game automap: layout, breadth-first placement, doors and bounded text. */
#define main identify_fixture_main
#include "test_identify.c"
#undef main

static ROOM_INDEX_DATA destinations[6];
static EXIT_DATA doors[6];
static void room_fixture(void)
{
    fixture(); memset(destinations, 0, sizeof destinations); memset(doors, 0, sizeof doors);
    room.name = "A quiet chamber"; room.description = "Stone walls surround you.\n\r";
    room.sector_type = SECT_INSIDE;
    for (int n = 0; n < 6; n++)
    {
        destinations[n].vnum = 910 + n; destinations[n].name = "A distant passage";
        destinations[n].description = "A distant passage stretches onward.\n\r";
        destinations[n].area = &area; destinations[n].sector_type = SECT_FIELD;
        destinations[n].light = 1; doors[n].to_room = destinations + n;
        doors[n].keyword = "wooden gate"; doors[n].exit_info = EX_ISDOOR;
        room.exit[n] = doors + n;
    }
}

#define GRID 7
static ROOM_INDEX_DATA lattice[GRID][GRID];
static EXIT_DATA links[GRID][GRID][4];
static char rendered[MSL * 3];

/* Plain text as a non-ANSI client sees it. */
static void strip(const char *in, char *out, size_t size)
{
    size_t j = 0;
    for (size_t i = 0; in[i] != '\0' && j + 1 < size; i++)
    {
        if (in[i] != '#') { out[j++] = in[i]; continue; }
        if (in[i + 1] == '\0') { out[j++] = '#'; break; }
        i++;
        if (in[i] == '#') out[j++] = '#';
        else if (in[i] == '-') out[j++] = '~';
        else if (in[i] == '+') out[j++] = '%';
    }
    out[j] = '\0';
}

/* A GRID x GRID block of rooms joined north/east/south/west. */
static void build_lattice(void)
{
    static const int dx[4] = { 0, 1, 0, -1 }, dy[4] = { -1, 0, 1, 0 };
    memset(lattice, 0, sizeof lattice); memset(links, 0, sizeof links);
    for (int y = 0; y < GRID; y++) for (int x = 0; x < GRID; x++)
    {
        ROOM_INDEX_DATA *r = &lattice[y][x];
        r->vnum = 2000 + y * GRID + x; r->name = "Lattice"; r->description = "";
        r->sector_type = (x + y) % SECT_MAX; r->light = 1; r->area = &area;
        for (int d = 0; d < 4; d++)
        {
            int nx = x + dx[d], ny = y + dy[d];
            if (nx < 0 || ny < 0 || nx >= GRID || ny >= GRID) continue;
            links[y][x][d].to_room = &lattice[ny][nx];
            r->exit[d] = &links[y][x][d];
        }
    }
}

static void render(ROOM_INDEX_DATA *where, const char *text, bool exits, bool legend, char *plain)
{
    automap_render(&actor, where, text, exits, legend, rendered, sizeof rendered);
    assert(strlen(rendered) < sizeof rendered);
    strip(rendered, plain, MSL * 3);
}

/* Row y (0..8) of the grid in plain output: the 11 cells between the bars. */
static const char *grid_row(const char *plain, int y, char *cells)
{
    const char *p = plain;
    for (int n = 0; n <= y; n++) { p = strstr(p, "\n\r"); assert(p); p += 2; }
    assert(p[0] == '|' && p[12] == '|');
    memcpy(cells, p + 1, 11); cells[11] = '\0';
    return cells;
}

static void layout_and_glyphs(void)
{
    char plain[MSL * 3], cells[12];
    room_fixture(); build_lattice();
    render(&lattice[3][3], "", FALSE, FALSE, plain);
    /* Rooms on even offsets from the centre, exits between them, and
     * stubs off the edge where the lattice carries on. */
    assert(!strcmp(grid_row(plain, 4, cells), "-^-@-X-=-O-"));
    assert(!strcmp(grid_row(plain, 3, cells), " | | | | | "));
    assert(grid_row(plain, 0, cells)[5] != ' ' && grid_row(plain, 8, cells)[5] != ' ');
    assert(strstr(plain, "+-----------+ Lattice\n\r"));
    /* Plain ASCII only. */
    for (const unsigned char *c = (const unsigned char *)rendered; *c; c++) assert(*c < 128);
}

static void breadth_first_and_doors(void)
{
    char plain[MSL * 3], cells[12];
    static ROOM_INDEX_DATA a, b, c, d;
    static EXIT_DATA ab, ba, bc, cb, ad, da, loop;

    room_fixture();
    memset(&a, 0, sizeof a); memset(&b, 0, sizeof b); memset(&c, 0, sizeof c); memset(&d, 0, sizeof d);
    a.vnum = 3001; b.vnum = 3002; c.vnum = 3003; d.vnum = 3004;
    a.name = "Start"; b.name = c.name = d.name = "Elsewhere";
    a.light = b.light = c.light = d.light = 1;
    a.sector_type = SECT_CITY; b.sector_type = SECT_FOREST; c.sector_type = SECT_HILLS; d.sector_type = SECT_FIELD;
    ab.to_room = &b; ba.to_room = &a; bc.to_room = &c; cb.to_room = &b; ad.to_room = &d; da.to_room = &a;
    a.exit[DIR_EAST] = &ab; b.exit[DIR_WEST] = &ba; b.exit[DIR_EAST] = &bc; c.exit[DIR_WEST] = &cb;
    a.exit[DIR_SOUTH] = &ad; d.exit[DIR_NORTH] = &da;
    /* A twisted exit from d leads back to a: a must not be drawn twice. */
    loop.to_room = &a; d.exit[DIR_SOUTH] = &loop;
    /* The door east of b is closed: c is still mapped beyond it. */
    bc.exit_info = EX_ISDOOR | EX_CLOSED;
    render(&a, NULL, TRUE, FALSE, plain);
    grid_row(plain, 4, cells);
    assert(cells[5] == 'X' && cells[6] == '-' && cells[7] == '*' && cells[8] == '#' && cells[9] == '^');
    grid_row(plain, 6, cells);
    assert(cells[5] == '"');
    grid_row(plain, 7, cells);
    assert(cells[5] == '|');
    grid_row(plain, 8, cells);
    assert(cells[5] == ' ');  /* the looped room is not redrawn */
    assert(strstr(plain, "[Exits: east south]"));

    /* Unknown sector: no bug spam, still drawn. */
    b.sector_type = 99; render(&a, NULL, FALSE, FALSE, plain);
    grid_row(plain, 4, cells); assert(cells[7] == 'O');

    /* A dark room is a '?' unless the viewer can see in the dark. */
    b.sector_type = SECT_FOREST; b.light = 0; b.room_flags |= ROOM_DARK;
    render(&a, NULL, FALSE, FALSE, plain);
    grid_row(plain, 4, cells); assert(cells[7] == '?');
    actor.level = LEV_BUI; render(&a, NULL, FALSE, FALSE, plain);
    grid_row(plain, 4, cells); assert(cells[7] == '*');
    assert(strstr(plain, "Start  [3001]"));
}

static void bounded_text(void)
{
    static char text[MSL];
    char plain[MSL * 3];

    room_fixture(); build_lattice();
    /* Format directives in room text are printed, not interpreted. */
    render(&lattice[3][3], "%s%n%s%x 100%% sure", FALSE, FALSE, plain);
    assert(strstr(plain, "%s%n%s%x 100%% sure"));

    for (int mode = 0; mode < 6; mode++)
    {
        size_t n = 0;
        while (n + 8 < sizeof text - 1)
        {
            switch (mode)
            {
                case 0: text[n++] = 'x'; break;                         /* one huge word */
                case 1: memcpy(text + n, "#rab ", 5); n += 5; break;    /* coloured words */
                case 2: text[n++] = '#'; break;                         /* all escapes */
                case 3: memcpy(text + n, "word\n\r  ", 8); n += 8; break;
                case 4: memcpy(text + n, "##a ", 4); n += 4; break;     /* literal hashes */
                case 5: text[n] = (char)(n % 7 == 0 ? ' ' : 'a' + n % 26); n++; break;
            }
        }
        text[n] = '\0';
        render(&lattice[3][3], text, mode % 2, FALSE, plain);
        /* No line is wider than map + text, and no escape is cut in half. */
        for (char *line = plain, *end; *line; line = end + 2)
        {
            end = strstr(line, "\n\r");
            assert(end != NULL);
            assert(end - line <= 14 + 77);
        }
        size_t len = strlen(rendered), hashes = 0;
        while (hashes < len && rendered[len - hashes - 1] == '#') hashes++;
        assert(hashes % 2 == 0);
    }

    /* Wrapping keeps words whole and counts only visible characters. */
    render(&lattice[3][3],
        "#gThe quick brown fox jumps over the lazy dog while the green dragon sleeps soundly "
        "beneath a great ancient oak whose roots twist far into the dark earth below.#n",
        FALSE, FALSE, plain);
    assert(strstr(plain, "The quick brown fox"));
    assert(!strstr(plain, "slee\n\r"));
    assert(strstr(rendered, "#g"));
}

static void look_map_and_toggles(void)
{
    char empty[] = "", none[] = "";

    /* look with automap: one exits line, map frame, description beside it. */
    room_fixture(); SET_BIT(actor.act, PLR_AUTOMAP | PLR_AUTOEXIT);
    do_look(&actor, empty);
    assert(strstr(output, "+-----------+ A quiet chamber"));
    assert(strstr(output, "Stone walls surround you."));
    char *first = strstr(output, "[Exits:");
    assert(first && !strstr(first + 1, "[Exits:"));
    assert(strstr(output, "up down"));

    /* Brief turns the map off along with descriptions. */
    room_fixture(); SET_BIT(actor.act, PLR_AUTOMAP | PLR_BRIEF);
    do_look(&actor, empty);
    assert(!strstr(output, "+-----------+") && strstr(output, "A quiet chamber"));

    /* Without automap, look is unchanged. */
    room_fixture(); do_look(&actor, empty);
    assert(!strstr(output, "+-----------+"));

    /* The map command shows a key, and closed doors as '#'. */
    room_fixture(); doors[0].exit_info |= EX_CLOSED;
    do_map(&actor, none);
    assert(strstr(output, "closed door") && strstr(output, "X you"));
    assert(strstr(output, "(north)"));

    /* Up and down exits are marked north-east of their room. */
    room_fixture(); do_map(&actor, none);
    {
        char plain[MSL * 3], cells[12];
        strip(output, plain, sizeof plain);
        assert(grid_row(plain, 3, cells)[6] == 'B');
        assert(strstr(plain, "u/d up/down B both"));
        room.exit[DIR_DOWN] = NULL; render(&room, NULL, FALSE, FALSE, plain);
        assert(grid_row(plain, 3, cells)[6] == 'u');
        room.exit[DIR_UP] = NULL; destinations[0].exit[DIR_DOWN] = &doors[5];
        render(&room, NULL, FALSE, FALSE, plain);
        assert(grid_row(plain, 3, cells)[6] == ' ' && cells[5] == '|');
        assert(grid_row(plain, 1, cells)[6] == 'd');
    }

    /* map large: a wider grid, still bounded, still one X. */
    room_fixture(); build_lattice(); actor.in_room = &lattice[3][3];
    char large_arg[] = "large"; do_map(&actor, large_arg);
    {
        char *frame = strstr(output, "+-------------------------+");
        assert(frame && strstr(frame + 1, "+-------------------------+"));
        assert(strstr(output, "\n\r|      *-^-@-X-=-O-~      | u/d up/down B both\n\r"));
        assert(strstr(output, "\n\r|      O-O-\"-*-^-@-=      | X you"));
    }
    room_fixture(); char junk[] = "sideways"; do_map(&actor, junk);
    assert(strstr(output, "Syntax: map") && !strstr(output, "+---"));

    /* Blind or too dark: no map. */
    room_fixture(); SET_BIT(actor.affected_by, AFF_BLIND); do_map(&actor, none);
    assert(!strstr(output, "+-----------+"));
    room_fixture(); room.light = 0; room.room_flags |= ROOM_DARK; do_map(&actor, none);
    assert(strstr(output, "too dark"));

    /* Mobs never get a map. */
    room_fixture(); SET_BIT(actor.act, ACT_IS_NPC); do_map(&actor, none);
    assert(desc.outtop == 0);

    /* The toggle and config option. */
    room_fixture(); do_automap(&actor, none);
    assert(IS_SET(actor.act, PLR_AUTOMAP));
    do_automap(&actor, none);
    assert(!IS_SET(actor.act, PLR_AUTOMAP));
    char plus[] = "+automap"; do_config(&actor, plus);
    assert(IS_SET(actor.act, PLR_AUTOMAP));
    char show[] = ""; do_config(&actor, show);
    assert(strstr(output, "[+AUTOMAP"));
}

int main(void)
{
    layout_and_glyphs();
    breadth_first_and_doors();
    bounded_text();
    look_map_and_toggles();
    puts("Automap: layout, breadth-first placement, doors, darkness, bounded text and toggles passed.");
    return 0;
}
