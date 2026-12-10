/***************************************************************************
 *  Original Diku Mud copyright (C) 1990, 1991 by Sebastian Hammer,
 *  Michael Seifert, Hans Henrik St{rfeldt, Tom Madsen, and Katja Nyboe.
 *
 *  Merc Diku Mud improvments copyright (C) 1992, 1993 by Michael
 *  Chastain, Michael Quan, and Mitchell Tse.
 *
 *  In order to use any part of this Merc Diku Mud, you must comply with
 *  both the original Diku license in 'license.doc' as well the Merc
 *  license in 'license.txt'. In particular, you may not remove either of
 *  these copyright notices.
 *
 *  Much time and thought has gone into this software and you are
 *  benefitting. We hope that you share your changes too. What goes
 *  around, comes around.
 ***************************************************************************/
/***************************************************************************
 *  God Wars Mud improvements copyright (C) 1994, 1995, 1996 by Richard
 *  Woolcock. This mud is NOT to be copied in whole or in part, or to be
 *  run without the permission of Richard Woolcock. Nobody else has
 *  permission to authorise the use of this code.
 ***************************************************************************/
#include <stdio.h>
#include <string.h>
#include "merc.h"
#include "telnet_input.h"
#include "gmcp.h"
#include "classes/hybrid/access.h"

_Static_assert(sizeof(((DESCRIPTOR_DATA *)0)->gmcp_cache) == GMCP_CACHE_SIZE,
               "GMCP descriptor cache size mismatch");
_Static_assert(sizeof(((DESCRIPTOR_DATA *)0)->gmcp_room_cache) == GMCP_CACHE_SIZE,
               "GMCP room cache size mismatch");

static const char *const map_dir[MAX_DIR] = {"n", "e", "s", "w", "u", "d"};

bool gmcp_offer(DESCRIPTOR_DATA *d)
{
    static const unsigned char offer[] = {255, 251, GMCP_OPTION};
    if (d == NULL || d->gmcp_state > GMCP_DISABLED) return FALSE;
    if (d->gmcp_state != GMCP_NEW) return TRUE;
    if (!telnet_write(d, offer, sizeof(offer))) return FALSE;
    d->gmcp_state = GMCP_OFFERED;
    return TRUE;
}

void gmcp_negotiate(DESCRIPTOR_DATA *d, bool enable)
{
    /* DO is an acknowledgement of our WILL, not another offer. Repeated
     * acknowledgements never elicit a reply or force another snapshot.
     * Honor unsolicited DO/DONT too, as the GMCP specification requires. */
    if (d == NULL) return;
    unsigned char next = enable ? GMCP_ACTIVE : GMCP_DISABLED;
    if (d->gmcp_state != next) {
        d->gmcp_cache[0] = '\0';
        d->gmcp_room_cache[0] = '\0';
        mudforge_map_request(d, 0, 0);
    }
    d->gmcp_state = next;
}

bool gmcp_recover(DESCRIPTOR_DATA *d)
{
    /* Reset the inherited client before re-offering. No GMCP state is stored
     * in the v2 handoff; even an older executable's session starts cleanly.
     * Failed exec never reaches this path and leaves negotiation unchanged. */
    static const unsigned char reset[] = {255, 252, GMCP_OPTION,
                                         255, 251, GMCP_OPTION};
    if (d == NULL || !telnet_write(d, reset, sizeof(reset))) return FALSE;
    d->gmcp_state = GMCP_OFFERED;
    d->gmcp_cache[0] = '\0';
    d->gmcp_room_cache[0] = '\0';
    mudforge_map_request(d, 0, 0);   /* The client asks again after Char.Base. */
    return TRUE;
}

/* Read a whole-number JSON member such as "x":12 from a bounded message.
 * Anything malformed reads as absent. */
static bool json_number(const char *json, const char *key, long *value)
{
    char pattern[16];
    const char *p;
    long n = 0;
    bool negative = FALSE, digits = FALSE;

    snprintf(pattern, sizeof(pattern), "\"%s\"", key);
    if ((p = strstr(json, pattern)) == NULL) return FALSE;
    p += strlen(pattern);
    while (*p == ' ' || *p == '\t') p++;
    if (*p++ != ':') return FALSE;
    while (*p == ' ' || *p == '\t') p++;
    if (*p == '-') { negative = TRUE; p++; }
    for (; *p >= '0' && *p <= '9'; p++) {
        digits = TRUE;
        if (n < 100000) n = n * 10 + (*p - '0');
    }
    if (!digits) return FALSE;
    *value = negative ? -n : n;
    return TRUE;
}

/* Client messages are read, not trusted: only the MudForge map subscription
 * has an effect. Core.Hello, Core.Supports and the rest are ignored. */
void gmcp_receive(DESCRIPTOR_DATA *d, const unsigned char *data, size_t length)
{
    static const char range[] = "MudForge.Map.Range";
    char text[512];
    long x = 0, y = 0;

    if (d == NULL || data == NULL || d->gmcp_state != GMCP_ACTIVE) return;
    if (length >= sizeof(text)) return;
    memcpy(text, data, length);
    text[length] = '\0';
    if (strlen(text) != length) return;   /* Embedded NUL: not a GMCP message. */
    if (strncmp(text, range, sizeof(range) - 1) != 0) return;
    if (text[sizeof(range) - 1] != ' ' && text[sizeof(range) - 1] != '\0') return;
    if (!json_number(text, "x", &x) || !json_number(text, "y", &y)) return;
    mudforge_map_request(d, x, y);
}

/* Players are human; the Drow and Dragon classes are their own kind. MudForge
 * draws a player as "race/class". */
static const char *race_name(long class)
{
    return class == CLASS_DROW ? "drow" : class == CLASS_DRAGON ? "dragon" : "human";
}

static const char *class_name(long class)
{
    switch (class) {
    case CLASS_NONE: return "none";
    case CLASS_VAMPIRE: return "vampire";
    case CLASS_WEREWOLF: return "werewolf";
    case CLASS_SORCERER: return "sorcerer";
    case CLASS_HIGHLANDER: return "highlander";
    case CLASS_DROW: return "drow";
    case CLASS_NINJA: return "ninja";
    case CLASS_DRAGON: return "dragon";
    case CLASS_MAGE: return "mage";
    case CLASS_MONK: return "monk";
    case CLASS_ELEM: return "elemental";
    case CLASS_FAE: return "fae";
    default: return "unknown";
    }
}

/* Normal player names are ASCII letters, at most 12 bytes. Bound legacy or
 * damaged names to 64 bytes and escape every non-ASCII/control byte as JSON,
 * including IAC. No raw player text may become JSON or Telnet framing. */
static void identity_name(char out[385], const char *name)
{
    static const char hex[] = "0123456789abcdef";
    size_t used = 0;
    for (size_t i = 0; name != NULL && i < 64 && name[i] != '\0'; ++i) {
        unsigned char c = (unsigned char)name[i];
        if (c < 32 || c >= 127) {
            out[used++] = '\\'; out[used++] = 'u';
            out[used++] = '0'; out[used++] = '0';
            out[used++] = hex[c >> 4]; out[used++] = hex[c & 15];
        } else {
            if (c == '"' || c == '\\') out[used++] = '\\';
            out[used++] = (char)c;
        }
    }
    out[used] = '\0';
}

/* Room/area labels follow the same bounded JSON escaping as identity. Room
 * text can be legacy data, so never let it become raw JSON or Telnet framing. */
static void room_label(char out[385], const char *text)
{
    static const char hex[] = "0123456789abcdef";
    size_t used = 0;
    for (size_t i = 0; text != NULL && i < 64 && text[i] != '\0'; ++i) {
        unsigned char c = (unsigned char)text[i];
        /* Colour codes are "#x"; "##" is a literal '#'. */
        if (c == '#' && text[i + 1] != '\0') {
            if (text[++i] != '#') continue;
        }
        if (c < 32 || c >= 127) {
            out[used++] = '\\'; out[used++] = 'u';
            out[used++] = '0'; out[used++] = '0';
            out[used++] = hex[c >> 4]; out[used++] = hex[c & 15];
        } else {
            if (c == '"' || c == '\\') out[used++] = '\\';
            out[used++] = (char)c;
        }
    }
    out[used] = '\0';
}

/* Shared JSON text escaping for the MudForge map feed. */
void gmcp_text(char out[385], const char *text)
{
    room_label(out, text);
}

/* Quiet equivalent of the room-look visibility gates: telemetry must not
 * reveal rooms that ordinary play currently hides. Never call check_blind(),
 * which would emit text on every telemetry tick. */
static bool map_visible(CHAR_DATA *ch)
{
    CHAR_DATA *other;
    if (ch == NULL || ch->in_room == NULL || ch->position <= POS_SLEEPING)
        return FALSE;
    if (!(effective_holylight(ch) && !IS_EXTRA(ch, BLINDFOLDED)) &&
        !IS_ITEMAFF(ch, ITEMA_VISION)) {
        if (IS_EXTRA(ch, BLINDFOLDED) ||
            (IS_AFFECTED(ch, AFF_BLIND) && !effective_shadowsight(ch)))
            return FALSE;
    }
    if (!IS_BUI(ch)) {
        if (IS_EXTRA(ch, BLINDFOLDED)) return FALSE;
        for (other = ch->in_room->people; other != NULL; other = other->next_in_room)
            if (hybrid_drow_globe_active(other)) return FALSE;
        if (!effective_holylight(ch) && !IS_ITEMAFF(ch, ITEMA_VISION) &&
            !effective_nightsight(ch) && !IS_AFFECTED(ch, AFF_SHADOWPLANE) &&
            room_is_dark(ch->in_room)) return FALSE;
    }
    return TRUE;
}

/* Room.Info follows the GMCP Room package used by MudForge's map widget and
 * Mudlet mapping scripts. These rooms have no authored coordinates; clients
 * infer their layout while the player explores. Every exit carries its real
 * room number, closed doors included, so exits pair up on the map (MudForge
 * draws a missing exit as a wall); door state goes to the MudForge map feed.
 * Safe rooms are flagged "safe". */
static bool gmcp_room_update(DESCRIPTOR_DATA *d, ROOM_INDEX_DATA *room)
{
    char frame[GMCP_CACHE_SIZE];
    char name[385], area[385];
    size_t used;
    int count;
    bool first = TRUE;
    static const char *const unknown = "Unknown";

    if (d == NULL) return FALSE;
    if (room == NULL) {
        d->gmcp_room_cache[0] = '\0';
        return TRUE;
    }

    room_label(name, room->name != NULL ? room->name : unknown);
    room_label(area, room->area != NULL && room->area->name != NULL
                     ? room->area->name : unknown);
    count = snprintf(frame, sizeof(frame),
        "%c%c%cRoom.Info {\"num\":%ld,\"name\":\"%s\",\"area\":\"%s\","
        "\"zone\":\"%s\",\"environment\":\"%s\",\"terrain\":\"%s\","
        "\"exits\":{",
        255,250,GMCP_OPTION,room->vnum,name,area,area,
        sector_name(room->sector_type),sector_name(room->sector_type));
    if (count < 0 || (size_t)count >= sizeof(frame)) return FALSE;
    used = (size_t)count;

    for (long door = 0; door < MAX_DIR; ++door) {
        EXIT_DATA *exit = room->exit[door];
        if (exit == NULL || exit->to_room == NULL) continue;
        count = snprintf(frame + used, sizeof(frame) - used, "%s\"%s\":%ld",
                         first ? "" : ",", map_dir[door], exit->to_room->vnum);
        if (count < 0 || (size_t)count >= sizeof(frame) - used) return FALSE;
        used += (size_t)count;
        first = FALSE;
    }
    count = snprintf(frame + used, sizeof(frame) - used, "},\"flags\":[%s]}%c%c",
                     IS_SET(room->room_flags, ROOM_SAFE) ? "\"safe\"" : "", 255, 240);
    if (count < 0 || (size_t)count >= sizeof(frame) - used) return FALSE;
    used += (size_t)count;
    if (used >= sizeof(frame)) return FALSE;
    frame[used] = '\0';

    if (!strcmp(frame, d->gmcp_room_cache)) return TRUE;
    if (!telnet_write(d, (const unsigned char *)frame, used)) return FALSE;
    memcpy(d->gmcp_room_cache, frame, used + 1);
    return TRUE;
}

/* Identity and vitals share the authenticated-self privacy gate and cache.
 * Class is the existing primary class, never inferred hybrid ancestry. */
bool gmcp_update(DESCRIPTOR_DATA *d)
{
    char frame[GMCP_CACHE_SIZE];
    char name[385];
    char blood[96] = "null", ki[96] = "null", quint[96] = "null";
    char paradox[96] = "null", points[96] = "null", will[96] = "null";
    CHAR_DATA *ch;
    long hp = 0, maxhp = 0, mp = 0, maxmp = 0;
    if (d == NULL || d->gmcp_state > GMCP_DISABLED) return FALSE;
    if (d->gmcp_state != GMCP_ACTIVE) return TRUE;
    if (!descriptor_is_in_game(d)) {
        d->gmcp_cache[0] = '\0';
        d->gmcp_room_cache[0] = '\0';
        return TRUE; /* No authentication-shell telemetry. */
    }
    ch = d->character;
    if (d->original != NULL || ch == NULL || IS_NPC(ch) ||
        ch->pcdata == NULL || ch->desc != d ||
        IS_MORE(ch, MORE_HEAD) || IS_EXTRA(ch, EXTRA_OSWITCH)) ch = NULL;
    if (ch == NULL) d->gmcp_room_cache[0] = '\0';
    if (ch == NULL && d->gmcp_cache[0] == '\0') return TRUE;
    if (ch != NULL) {
        hp = ch->hit; maxhp = ch->max_hit;
        mp = ch->mana; maxmp = ch->max_mana;
        if (VAMP_PARENT(ch))
            snprintf(blood, sizeof(blood), "{\"current\":%ld,\"max\":%ld}",
                     VAMP_BLOOD(ch)[BLOOD_CURRENT], VAMP_BLOOD(ch)[BLOOD_POOL]);
        if (hybrid_power_parent(ch, CLASS_NINJA))
            snprintf(ki, sizeof(ki), "{\"current\":%ld,\"max\":300}",
                     *hybrid_ninja_field(ch, NINJA_KI));
        if (hybrid_mage_quint(ch) != NULL) {
            snprintf(quint, sizeof(quint), "{\"current\":%ld,\"max\":null}",
                     hybrid_mage_quint(ch)[BODY]);
            snprintf(paradox, sizeof(paradox), "{\"current\":%ld,\"max\":null}",
                     *hybrid_mage_paradox(ch));
        }
        /* The native pool first, else a secondary Drow's or Dragon's own. */
        if (IS_DROW(ch) || IS_DRAGON(ch))
            snprintf(points, sizeof(points), "{\"current\":%ld,\"max\":null}",
                     ch->pcdata->classpoints[CP_CURRENT]);
        else if (hybrid_power_parent(ch, CLASS_DROW))
            snprintf(points, sizeof(points), "{\"current\":%ld,\"max\":null}",
                     hybrid_drow_points_current(ch));
        else if (hybrid_power_parent(ch, CLASS_DRAGON))
            snprintf(points, sizeof(points), "{\"current\":%ld,\"max\":null}",
                     hybrid_dragon_points(ch));
        if (IS_WEREWOLF(ch))
            snprintf(will, sizeof(will), "{\"current\":%ld,\"max\":%ld}",
                     ch->pcdata->willpower[0], ch->pcdata->willpower[1]);
    }
    identity_name(name, ch ? ch->name : NULL);
    int count = snprintf(frame, sizeof(frame),
        "%c%c%cChar.Base {\"name\":\"%s\",\"level\":%ld,\"class\":\"%s\",\"race\":\"%s\"}%c%c"
        "%c%c%cChar.Vitals {\"hp\":%ld,\"maxhp\":%ld,\"mp\":%ld,\"maxmp\":%ld,"
        "\"mana\":%ld,\"maxmana\":%ld}%c%c"
        "%c%c%cAnathema.Vitals {\"available\":%s,\"class\":\"%s\","
        "\"blood\":%s,\"ki\":%s,\"quintessence\":%s,\"paradox\":%s,"
        "\"class_points\":%s,\"willpower\":%s}%c%c",
        255,250,GMCP_OPTION,name,ch ? ch->level : 0L,
        ch ? class_name(ch->class) : "none",ch ? race_name(ch->class) : "",255,240,
        255,250,GMCP_OPTION,hp,maxhp,mp,maxmp,mp,maxmp,255,240,
        255,250,GMCP_OPTION,ch ? "true" : "false",
        ch ? class_name(ch->class) : "none",blood,ki,quint,paradox,points,will,255,240);
    if (count < 0 || (size_t)count >= sizeof(frame)) return FALSE;
    if (strcmp(frame, d->gmcp_cache)) {
        if (!telnet_write(d, (const unsigned char *)frame, (size_t)count))
            return FALSE;
        memcpy(d->gmcp_cache, frame, (size_t)count + 1);
    }
    bool visible = map_visible(ch);
    if (!gmcp_room_update(d, visible ? ch->in_room : NULL)) return FALSE;
    return mudforge_map_update(d, ch, visible);
}
