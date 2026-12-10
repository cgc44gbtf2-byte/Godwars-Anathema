#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>
#include "merc.h"
#include "gmcp.h"
#include "telnet_input.h"

extern bool read_from_descriptor(DESCRIPTOR_DATA *d);
extern void read_from_buffer(DESCRIPTOR_DATA *d);
extern bool process_output(DESCRIPTOR_DATA *d, bool prompt);
static DESCRIPTOR_DATA d;
static CHAR_DATA ch, enemy;
static PC_DATA pc;
static AREA_DATA test_area;
static ROOM_INDEX_DATA test_room, north_room, south_room;
static EXIT_DATA north_exit, south_exit;
static int peer;

static void begin(void)
{
    int pair[2];
    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, pair) == 0);
    memset(&d, 0, sizeof(d)); memset(&ch, 0, sizeof(ch));
    memset(&pc, 0, sizeof(pc)); memset(&enemy, 0, sizeof(enemy));
    memset(&test_area, 0, sizeof(test_area));
    memset(&test_room, 0, sizeof(test_room));
    memset(&north_room, 0, sizeof(north_room));
    memset(&south_room, 0, sizeof(south_room));
    memset(&north_exit, 0, sizeof(north_exit));
    memset(&south_exit, 0, sizeof(south_exit));
    d.descriptor = pair[0]; peer = pair[1];
    assert(fcntl(pair[0], F_SETFL, O_NONBLOCK) == 0);
    d.outsize = 2000; d.outbuf = alloc_mem(d.outsize);
    d.outbuf[0] = '\0';
    d.connected = CON_PLAYING; d.character = &ch;
    ch.desc = &d; ch.pcdata = &pc; ch.name = "Self\"\\\n";
    ch.position = POS_STANDING;
    test_area.name = "Test Area";
    test_room.name = "Test Room"; test_room.vnum = 100;
    test_room.area = &test_area; test_room.sector_type = SECT_CITY;
    north_room.name = "North Room"; north_room.vnum = 101;
    north_room.area = &test_area; north_room.sector_type = SECT_FOREST;
    south_room.name = "South Room"; south_room.vnum = 102;
    south_room.area = &test_area; south_room.sector_type = SECT_FIELD;
    north_exit.to_room = &north_room;
    south_exit.to_room = &south_room; south_exit.exit_info = EX_CLOSED;
    test_room.exit[DIR_NORTH] = &north_exit;
    test_room.exit[DIR_SOUTH] = &south_exit;
    ch.in_room = &test_room;
    ch.level = LEV_IMP;
    ch.hit = 71; ch.max_hit = 100; ch.mana = 33; ch.max_mana = 99;
    ch.fighting = &enemy; enemy.hit = 987654321;
    enemy.name = "private-opponent";
    ch.blood[0] = 17; ch.blood[1] = 50;
    ch.quint[BODY] = 42; ch.paradox = 8;
    pc.classpoints[CP_CURRENT] = 77;
    pc.ninja[NINJA_KI] = 222;
    pc.willpower[0] = 7; pc.willpower[1] = 9;
}

static void finish(void)
{
    close((int)d.descriptor); close(peer);
    free_mem(d.outbuf, d.outsize);
}

static void clear_output(void)
{
    d.outtop = 0; d.outbuf[0] = '\0';
}

static void bytes(const unsigned char *p, size_t count)
{
    if (count) assert(write(peer, p, count) == (ssize_t)count);
    assert(read_from_descriptor(&d));
}

static void ack(bool enable)
{
    const unsigned char p[] = {255, enable ? 253 : 254, 201};
    for (size_t i = 0; i < sizeof(p); ++i) bytes(p + i, 1);
}

static void negotiation(void)
{
    begin();
    assert(gmcp_update(&d) && d.outtop == 0);
    assert(gmcp_offer(&d) && d.gmcp_state == GMCP_OFFERED);
    assert(d.outtop == 3 && !memcmp(d.outbuf, "\xff\xfb\xc9", 3));
    assert(gmcp_offer(&d) && d.outtop == 3);
    clear_output(); ack(TRUE);
    assert(d.gmcp_state == GMCP_ACTIVE && gmcp_update(&d));
    long size = d.outtop;
    assert(size > 0);
    ack(TRUE); assert(gmcp_update(&d) && d.outtop == size);
    clear_output(); ack(FALSE);
    assert(gmcp_update(&d) && gmcp_offer(&d) && d.outtop == 0);
    ack(FALSE); assert(d.outtop == 0);
    ack(TRUE); assert(gmcp_update(&d) && d.outtop > 0);
    assert(d.inbuf[0] == '\0');
    finish();
}

static void classes(void)
{
    static const long ids[] = {CLASS_VAMPIRE,CLASS_WEREWOLF,CLASS_SORCERER,
        CLASS_HIGHLANDER,CLASS_DROW,CLASS_NINJA,CLASS_DRAGON,CLASS_MAGE,
        CLASS_MONK,CLASS_ELEM,CLASS_NONE,-1};
    static const char *names[] = {"vampire","werewolf","sorcerer","highlander",
        "drow","ninja","dragon","mage","monk","elemental","none","unknown"};
    begin(); ack(TRUE);
    for (size_t i = 0; i < sizeof(ids)/sizeof(*ids); ++i) {
        char expected[80];
        ch.class = ids[i]; clear_output();
        assert(gmcp_update(&d) && d.outtop > 0);
        snprintf(expected, sizeof(expected), "\"class\":\"%s\"", names[i]);
        assert(strstr(d.outbuf, expected));
        assert(strstr(d.outbuf, "Char.Vitals {\"hp\":71,\"maxhp\":100,\"mp\":33,\"maxmp\":99,\"mana\":33,\"maxmana\":99}"));
        assert(strstr(d.outbuf, "\"available\":true"));
        assert(!strstr(d.outbuf, ch.name) && !strstr(d.outbuf, enemy.name));
        assert(strstr(d.outbuf, "Char.Base {\"name\":\"Self\\\"\\\\\\u000a\","));
        assert(!strstr(d.outbuf, "987654321"));
        assert(strstr(d.outbuf, ids[i]==CLASS_VAMPIRE ?
            "\"blood\":{\"current\":17,\"max\":50}" : "\"blood\":null"));
        assert(strstr(d.outbuf, ids[i]==CLASS_NINJA ?
            "\"ki\":{\"current\":222,\"max\":300}" : "\"ki\":null"));
        assert(strstr(d.outbuf, ids[i]==CLASS_MAGE ?
            "\"quintessence\":{\"current\":42,\"max\":null}" : "\"quintessence\":null"));
        assert(strstr(d.outbuf, ids[i]==CLASS_MAGE ?
            "\"paradox\":{\"current\":8,\"max\":null}" : "\"paradox\":null"));
        assert(strstr(d.outbuf, ids[i]==CLASS_DROW || ids[i]==CLASS_DRAGON ?
            "\"class_points\":{\"current\":77,\"max\":null}" : "\"class_points\":null"));
        assert(strstr(d.outbuf, ids[i]==CLASS_WEREWOLF ?
            "\"willpower\":{\"current\":7,\"max\":9}" : "\"willpower\":null"));
        clear_output(); assert(gmcp_update(&d) && d.outtop == 0);
    }
    finish();
}

static void room_mapping(void)
{
    begin(); ack(TRUE);
    assert(gmcp_update(&d));
    assert(strstr(d.outbuf,
        "Room.Info {\"num\":100,\"name\":\"Test Room\",\"area\":\"Test Area\","
        "\"zone\":\"Test Area\",\"environment\":\"city\",\"terrain\":\"city\","
        "\"exits\":{\"n\":101,\"s\":102},\"flags\":[]}"));
    /* A closed door keeps its real number so the map pairs both sides. */
    clear_output();

    --ch.hit; /* Vitals may change without resending the room map record. */
    assert(gmcp_update(&d) && d.outtop > 0);
    assert(strstr(d.outbuf, "Char.Vitals"));
    assert(!strstr(d.outbuf, "Room.Info"));
    clear_output();

    north_room.name = "North \"room\"\n";
    ch.in_room = &north_room;
    assert(gmcp_update(&d) && d.outtop > 0);
    assert(strstr(d.outbuf,
        "Room.Info {\"num\":101,\"name\":\"North \\\"room\\\"\\u000a\""));
    clear_output();
    assert(gmcp_update(&d) && d.outtop == 0); /* Unchanged room is cached. */

    /* Changing room metadata or an open exit invalidates the independent cache. */
    north_room.sector_type = SECT_HILLS;
    assert(gmcp_update(&d) && strstr(d.outbuf, "\"environment\":\"hills\""));
    clear_output();
    test_room.exit[DIR_SOUTH] = &south_exit;
    south_exit.exit_info = 0;
    test_room.room_flags |= ROOM_SAFE;
    ch.in_room = &test_room;
    assert(gmcp_update(&d) && strstr(d.outbuf, "\"s\":102"));
    assert(strstr(d.outbuf, "\"flags\":[\"safe\"]"));
    test_room.room_flags &= ~ROOM_SAFE;
    clear_output();
    ch.position = POS_SLEEPING;
    assert(gmcp_update(&d) && !strstr(d.outbuf, "Room.Info"));
    assert(d.gmcp_room_cache[0] == '\0');
    ch.position = POS_STANDING;
    assert(gmcp_update(&d) && strstr(d.outbuf, "Room.Info"));
    clear_output();
    ch.level = 2; ch.affected_by |= AFF_BLIND;
    assert(gmcp_update(&d) && !strstr(d.outbuf, "Room.Info"));
    ch.affected_by &= ~AFF_BLIND;
    test_room.room_flags |= ROOM_DARK;
    clear_output();
    assert(gmcp_update(&d) && !strstr(d.outbuf, "Room.Info"));
    test_room.room_flags &= ~ROOM_DARK;
    assert(gmcp_update(&d) && strstr(d.outbuf, "Room.Info"));
    finish();
}

static void privacy(void)
{
    begin(); ack(TRUE);
    d.connected = CON_GET_OLD_PASSWORD;
    assert(gmcp_update(&d) && d.outtop == 0);
    d.connected = CON_PLAYING;
    assert(gmcp_update(&d) && d.outtop > 0);
    assert(strstr(d.outbuf, "Room.Info"));
    clear_output();
    d.original = &enemy;
    assert(gmcp_update(&d) && strstr(d.outbuf, "\"available\":false"));
    assert(strstr(d.outbuf, "\"hp\":0,\"maxhp\":0"));
    assert(strstr(d.outbuf, "\"mp\":0,\"maxmp\":0,\"mana\":0,\"maxmana\":0"));
    assert(strstr(d.outbuf, "Char.Base {\"name\":\"\",\"level\":0,\"class\":\"none\",\"race\":\"\"}"));
    assert(!strstr(d.outbuf, "Room.Info"));
    assert(d.gmcp_room_cache[0] == '\0');
    clear_output(); assert(gmcp_update(&d) && d.outtop == 0);
    d.original = NULL; SET_BIT(ch.act, ACT_IS_NPC);
    assert(gmcp_update(&d) && d.outtop == 0);
    REMOVE_BIT(ch.act, ACT_IS_NPC); ch.desc = NULL;
    assert(gmcp_update(&d) && d.outtop == 0);
    ch.desc = &d; ch.pcdata = NULL;
    assert(gmcp_update(&d) && d.outtop == 0);
    ch.pcdata = &pc; SET_BIT(ch.more, MORE_HEAD);
    assert(gmcp_update(&d) && d.outtop == 0);
    REMOVE_BIT(ch.more, MORE_HEAD);
    SET_BIT(ch.extra, EXTRA_OSWITCH);
    assert(gmcp_update(&d) && d.outtop == 0);
    REMOVE_BIT(ch.extra, EXTRA_OSWITCH);
    const long editors[] = {CON_NOTE_TO,CON_NOTE_FINISH,CON_AEDITOR,
                           CON_REDITOR,CON_OEDITOR,CON_MEDITOR};
    for (size_t i = 0; i < sizeof(editors)/sizeof(*editors); ++i) {
        d.connected = editors[i]; ++ch.hit;
        assert(gmcp_update(&d) && strstr(d.outbuf, "\"available\":true"));
        clear_output();
    }
    finish();
}

static void updates_and_wire(void)
{
    begin(); ack(TRUE);
    assert(gmcp_update(&d)); clear_output();
    --ch.hit; --ch.mana;
    assert(gmcp_update(&d) && d.outtop > 0);
    assert(strstr(d.outbuf, "\"hp\":70") && strstr(d.outbuf, "\"mp\":32"));
    unsigned char expected[GMCP_CACHE_SIZE], actual[GMCP_CACHE_SIZE];
    size_t size = (size_t)d.outtop;
    memcpy(expected, d.outbuf, size);
    assert(process_output(&d, FALSE) && d.outtop == 0);
    assert(recv(peer, actual, size, MSG_WAITALL) == (ssize_t)size);
    assert(!memcmp(expected, actual, size));
    assert(gmcp_update(&d) && d.outtop == 0);
    ch.hit = LONG_MIN; ch.max_hit = LONG_MAX;
    ch.mana = LONG_MAX; ch.max_mana = LONG_MIN;
    ch.class = CLASS_VAMPIRE; ch.blood[0] = LONG_MIN; ch.blood[1] = LONG_MAX;
    assert(gmcp_update(&d) && d.outtop < GMCP_CACHE_SIZE);
    assert(d.outtop == (long)strlen(d.outbuf));
    finish();
}

/* MudForge's documented status widget uses mana/maxmana. Existing Mudlet
 * consumers keep mp/maxmp; both pairs must be exact aliases, not new stats. */
static void mudforge_fields(void)
{
    const long values[]={LONG_MIN,-123,-1,0,1,123,LONG_MAX};
    const long ids[]={CLASS_VAMPIRE,CLASS_WEREWOLF,CLASS_SORCERER,
        CLASS_HIGHLANDER,CLASS_DROW,CLASS_NINJA,CLASS_DRAGON,CLASS_MAGE,
        CLASS_MONK,CLASS_ELEM,CLASS_NONE,-1};
    unsigned cases=0;
    begin();ack(TRUE);
    for(unsigned cls=0;cls<12;cls++)for(unsigned a=0;a<7;a++)
    for(unsigned b=0;b<7;b++) {
        char expected[512];
        ch.class=ids[cls];
        ch.hit=values[a];ch.max_hit=values[b];
        ch.mana=values[6-a];ch.max_mana=values[6-b];
        clear_output();
        assert(gmcp_update(&d));
        int n=snprintf(expected,sizeof expected,
            "Char.Vitals {\"hp\":%ld,\"maxhp\":%ld,\"mp\":%ld,\"maxmp\":%ld,"
            "\"mana\":%ld,\"maxmana\":%ld}",
            ch.hit,ch.max_hit,ch.mana,ch.max_mana,ch.mana,ch.max_mana);
        assert(n>0&&(size_t)n<sizeof expected&&strstr(d.outbuf,expected));
        assert(!strstr(d.outbuf,"\"movement\"")&&!strstr(d.outbuf,"\"maxmove\""));
        clear_output();assert(gmcp_update(&d)&&d.outtop==0);
        ++cases;
    }
    assert(cases==588);
    finish();
}

static void payloads_and_recovery(void)
{
    static const unsigned char packet[] = "\xff\xfa\xc9" "Core.Hello "
        "{\"client\":\"fake\\nshutdown\"}\xff\xff\0\n\xff\xf0look\n";
    begin(); ack(TRUE);
    for (size_t i=0; i<sizeof(packet)-1; ++i) bytes(packet+i,1);
    read_from_buffer(&d); assert(!strcmp(d.incomm, "look"));
    d.incomm[0] = '\0'; /* The interpreter clears each completed command. */
    assert(gmcp_update(&d)); clear_output();
    assert(gmcp_recover(&d) && d.gmcp_state == GMCP_OFFERED);
    assert(d.outtop==6 && !memcmp(d.outbuf,"\xff\xfc\xc9\xff\xfb\xc9",6));
    clear_output(); assert(gmcp_update(&d) && d.outtop==0);
    ack(FALSE); ack(TRUE);
    assert(gmcp_update(&d) && d.outtop>0);
    finish();
}

static void limits(void)
{
    begin(); ack(TRUE);
    free_mem(d.outbuf,d.outsize); d.outsize=128000; d.outbuf=alloc_mem(d.outsize);
    d.outtop=127998; d.outbuf[d.outtop]='\0';
    assert(!gmcp_update(&d) && d.outtop==127998 && d.gmcp_cache[0]=='\0');
    assert(!telnet_write(&d,NULL,1));
    assert(!telnet_write(&d,(const unsigned char *)"x",(size_t)-1));
    clear_output(); d.gmcp_state=255;
    assert(!gmcp_update(&d) && !gmcp_offer(&d));
    assert(!gmcp_update(NULL) && !gmcp_offer(NULL) && !gmcp_recover(NULL));
    finish();
}

static void snoop_privacy(void)
{
    DESCRIPTOR_DATA watcher;
    CHAR_DATA staff;
    unsigned char wire[GMCP_CACHE_SIZE+32];
    begin(); ack(TRUE); assert(gmcp_update(&d));
    size_t size=(size_t)d.outtop;
    memcpy(wire,d.outbuf,size); memcpy(wire+size,"visible text",12); size+=12;
    memset(&staff,0,sizeof(staff)); staff.level=LEV_IMP;
    for (size_t cut=0;cut<=size;++cut) {
        memset(&watcher,0,sizeof(watcher));
        watcher.character=&staff; watcher.outsize=2000;
        watcher.outbuf=alloc_mem(watcher.outsize);
        watcher.outbuf[0]='\0';
        d.telnet_output_state=TELNET_DATA; d.snoop_text_started=FALSE;
        d.snoop_by=NULL;
        telnet_snoop_output(&d,wire,cut); /* Attach even in the middle of SB. */
        d.snoop_by=&watcher;
        telnet_snoop_output(&d,wire+cut,size-cut);
        assert(!strstr(watcher.outbuf,"Char.Vitals"));
        assert(!strstr(watcher.outbuf,"Char.Base"));
        assert(!strstr(watcher.outbuf,"Room.Info"));
        assert(!strstr(watcher.outbuf,"Self"));
        assert(!strstr(watcher.outbuf,"Anathema.Vitals"));
        assert(!strstr(watcher.outbuf,"\"hp\""));
        assert(!memchr(watcher.outbuf,255,(size_t)watcher.outtop));
        if (cut <= size-12) assert(strstr(watcher.outbuf,"visible text"));
        free_mem(watcher.outbuf,watcher.outsize);
    }
    memset(&watcher,0,sizeof(watcher)); watcher.character=&staff;
    watcher.outsize=2000; watcher.outbuf=alloc_mem(watcher.outsize);
    watcher.outbuf[0]='\0';
    d.snoop_by=&watcher; d.telnet_output_state=TELNET_DATA;
    d.snoop_text_started=FALSE;
    assert(telnet_write(&d,(const unsigned char *)"visible text",12));
    assert(process_output(&d,FALSE));
    assert(strstr(watcher.outbuf,"visible text") && !strstr(watcher.outbuf,"Vitals"));
    assert(!d.snoop_text_started);
    free_mem(watcher.outbuf,watcher.outsize);
    d.snoop_by=NULL;
    finish();
}

static void identity(void)
{
    char byte[2] = {0,0}, expected[128], long_name[65];
    begin(); ack(TRUE);
    for (unsigned c = 1; c <= 255; ++c) {
        byte[0] = (char)c; ch.name = byte; clear_output();
        assert(gmcp_update(&d));
        if (c < 32 || c >= 127)
            snprintf(expected,sizeof expected,"Char.Base {\"name\":\"\\u%04x\",",c);
        else if (c == '"' || c == '\\')
            snprintf(expected,sizeof expected,"Char.Base {\"name\":\"\\%c\",",c);
        else
            snprintf(expected,sizeof expected,"Char.Base {\"name\":\"%c\",",c);
        assert(strstr(d.outbuf,expected));
        assert(d.outtop < GMCP_CACHE_SIZE && d.outtop == (long)strlen(d.outbuf));
    }
    /* Deliberately non-terminated input: the exporter must not read byte 65. */
    char bounded[64];
    memset(bounded,255,sizeof bounded); ch.name = bounded;
    ch.level = LONG_MIN; clear_output();
    assert(gmcp_update(&d) && strstr(d.outbuf,"\"level\":-"));
    assert(strstr(d.outbuf,"\\u00ff\\u00ff"));
    memset(long_name,'A',64); long_name[64]='\0';
    ch.name = long_name; clear_output(); assert(gmcp_update(&d));
    assert(strstr(d.outbuf,long_name));
    ch.name = NULL; ch.level = LONG_MAX; clear_output();
    assert(gmcp_update(&d) && strstr(d.outbuf,"Char.Base {\"name\":\"\","));
    clear_output(); assert(gmcp_update(&d) && d.outtop == 0);
    ch.name = "Luto"; clear_output();
    assert(gmcp_update(&d) && strstr(d.outbuf,"\"name\":\"Luto\""));
    clear_output(); --ch.level;
    assert(gmcp_update(&d) && d.outtop > 0);
    clear_output(); d.connected = CON_GET_OLD_PASSWORD;
    assert(gmcp_update(&d) && d.outtop == 0 && d.gmcp_cache[0] == '\0');
    d.connected = CON_PLAYING;
    assert(gmcp_update(&d) && strstr(d.outbuf,"\"name\":\"Luto\""));
    finish();
}

/* Independent Python JSON decoding can exercise the actual engine output. */
static void identity_wire(void)
{
    char byte[2] = {0,0};
    begin(); ack(TRUE);
    for (unsigned c = 1; c <= 255; ++c) {
        byte[0] = (char)c; ch.name = byte; clear_output();
        assert(gmcp_update(&d));
        assert(fwrite(d.outbuf,1,(size_t)d.outtop,stdout) == (size_t)d.outtop);
    }
    finish();
}


static void client_message(const char *text)
{
    unsigned char frame[1024];
    size_t n = strlen(text);
    assert(n + 5 < sizeof frame);
    frame[0] = 255; frame[1] = 250; frame[2] = 201;
    memcpy(frame + 3, text, n);
    frame[n + 3] = 255; frame[n + 4] = 240;
    /* One byte per read: subnegotiation state must survive split reads. */
    for (size_t i = 0; i < n + 5; ++i) bytes(frame + i, 1);
}

/* MudForge.Map: opt-in, clamped, answered every time, own room only. */
static void mudforge_map(void)
{
    begin(); ack(TRUE);
    ch.fighting = NULL;
    test_room.people = &ch; ch.next_in_room = &enemy;
    enemy.in_room = &test_room; enemy.act = ACT_IS_NPC | ACT_AGGRESSIVE;
    enemy.short_descr = "a #Rred#n goblin"; enemy.level = 30;
    enemy.position = POS_STANDING;
    south_exit.exit_info = EX_ISDOOR | EX_CLOSED;
    assert(gmcp_update(&d) && !strstr(d.outbuf, "MudForge.Map"));   /* Not subscribed. */
    clear_output();

    client_message("Core.Hello {\"client\":\"MudForge\",\"version\":\"2\"}");
    client_message("Core.Supports.Set [\"Char 1\",\"Room 1\"]");
    client_message("MudForge.Map.Range {\"x\":\"a\",\"y\":3}");      /* Malformed. */
    client_message("MudForge.Map.RangeX {\"x\":5,\"y\":5}");         /* Other name. */
    assert(d.map_range_x == 0 && gmcp_update(&d) && !strstr(d.outbuf, "MudForge.Map"));
    clear_output();

    client_message("MudForge.Map.Range {\"x\":40,\"y\":3}");
    assert(d.map_range_x == 12 && d.map_range_y == 3);               /* Clamped. */
    assert(gmcp_update(&d));
    assert(strstr(d.outbuf, "MudForge.Map.Env {\"hour\":"));
    assert(strstr(d.outbuf, "\"sky\":") && strstr(d.outbuf, "\"wind\":"));
    assert(strstr(d.outbuf, "MudForge.Map.View {\"range\":[12,3],\"ents\":[["));
    assert(strstr(d.outbuf, ",100,5,30,\"a red goblin\"]"));         /* Creature+aggressive, colour stripped. */
    assert(!strstr(d.outbuf, "Self"));                                 /* Never the player. */
    assert(strstr(d.outbuf, "\"doors\":[[100,32]]"));                 /* South closed. */
    clear_output();
    assert(gmcp_update(&d) && d.outtop == 0);                          /* Unchanged: quiet. */

    client_message("MudForge.Map.Range {\"x\":12,\"y\":3}");          /* Same range: answered anyway. */
    assert(gmcp_update(&d) && strstr(d.outbuf, "MudForge.Map.Env") && strstr(d.outbuf, "MudForge.Map.View"));
    clear_output();

    SET_BIT(south_exit.exit_info, EX_LOCKED);
    assert(gmcp_update(&d) && strstr(d.outbuf, "\"doors\":[[100,48]]"));
    clear_output();

    /* Cannot see the room: nobody listed, no doors. */
    ch.affected_by |= AFF_BLIND; ch.level = 2;
    assert(gmcp_update(&d) && strstr(d.outbuf, "\"ents\":[]}"));
    ch.affected_by &= ~AFF_BLIND; ch.level = LEV_IMP;
    clear_output();

    /* An oversized subnegotiation is dropped whole. */
    {
        char big[700];
        memset(big, 'x', sizeof big - 1); big[sizeof big - 1] = '\0';
        static const char head[] = "MudForge.Map.Range {\"x\":0,\"y\":0} ";
        memcpy(big, head, sizeof head - 1);   /* No NUL: the message stays long. */
        client_message(big);
        assert(d.map_range_x == 12);
    }

    client_message("MudForge.Map.Range {\"x\":0,\"y\":0}");          /* Stop. */
    assert(d.map_range_x == 0);
    assert(gmcp_update(&d));
    clear_output(); enemy.level = 31;
    assert(gmcp_update(&d) && !strstr(d.outbuf, "MudForge.Map"));
    finish();
    test_room.people = NULL;
}

int main(int argc, char **argv)
{
    if (argc == 2 && !strcmp(argv[1],"--identity-wire")) {
        identity_wire(); return 0;
    }
    identity();
    mudforge_fields();
    negotiation(); classes(); room_mapping(); privacy(); updates_and_wire();
    payloads_and_recovery(); limits(); snoop_privacy(); mudforge_map();
    puts("GMCP identity/255 name bytes, ten-class private snapshots, Room.Info mapping, 588 MudForge alias cases, snoop isolation, cache, wire, recovery, bounds and MudForge.Map feed passed");
    return 0;
}
