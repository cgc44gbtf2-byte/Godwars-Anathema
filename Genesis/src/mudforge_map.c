/* MudForge graphical map feed (the "MudForge.Map" GMCP package).
 *
 * Opt-in: nothing is sent until the client subscribes with
 * MudForge.Map.Range, which is answered every time with Env and View.
 *
 * Privacy: View lists only who the player can see in their own room - what
 * "look" shows - never neighbouring rooms, so the map cannot scout for hidden
 * or distant players. While the player cannot see the room (blind, asleep,
 * darkness), View is empty and carries no doors. */
#include <stdio.h>
#include <string.h>
#include "merc.h"
#include "telnet_input.h"
#include "gmcp.h"

#define MAP_RANGE_LIMIT 12     /* MudForge suggests clamping to 12. */
#define MAP_MAX_ENTITIES 40    /* A crowded room still fits one frame. */

static long next_map_id;

static long map_id(CHAR_DATA *ch)
{
    if (ch->map_id == 0) ch->map_id = ++next_map_id;   /* Never reused. */
    return ch->map_id;
}

void mudforge_map_request(DESCRIPTOR_DATA *d, long x, long y)
{
    if (d == NULL) return;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x > MAP_RANGE_LIMIT) x = MAP_RANGE_LIMIT;
    if (y > MAP_RANGE_LIMIT) y = MAP_RANGE_LIMIT;
    if (x == 0 && y == 0) {
        d->map_range_x = d->map_range_y = 0;
    } else {
        /* At least 1 each way: a granted range of 0 would read as "stop". */
        d->map_range_x = x ? x : 1;
        d->map_range_y = y ? y : 1;
    }
    /* Every Range is answered with Env and View, even if unchanged. */
    d->map_env_cache[0] = '\0';
    d->map_view_cache[0] = '\0';
}

static bool send_frame(DESCRIPTOR_DATA *d, char *cache, size_t cache_size,
                       const char *frame, size_t length)
{
    if (length >= cache_size) return FALSE;
    if (!strcmp(frame, cache)) return TRUE;
    if (!telnet_write(d, (const unsigned char *)frame, length)) return FALSE;
    memcpy(cache, frame, length + 1);
    return TRUE;
}

/* MudForge sky: 0 clear, 1 cloudy, 2 rain, 3 storm. Wind follows the
 * weather (the game has no wind of its own). */
static void environment(long *sky, long *wind)
{
    switch (weather_info.sky) {
    case SKY_CLOUDY:    *sky = 1; *wind = 1; break;
    case SKY_RAINING:   *sky = 2; *wind = 2; break;
    case SKY_LIGHTNING: *sky = 3; *wind = 4; break;
    default:            *sky = 0; *wind = 0; break;
    }
}

static long entity_flags(CHAR_DATA *viewer, CHAR_DATA *other)
{
    long flags = IS_NPC(other) ? 1 : 32;
    if (other->fighting != NULL) flags |= 2;
    if (IS_NPC(other) && IS_SET(other->act, ACT_AGGRESSIVE)) flags |= 4;
    if (IS_NPC(other) && other->pIndexData != NULL && other->pIndexData->pShop != NULL)
        flags |= 8;
    if (is_same_group(viewer, other)) flags |= 16;
    return flags;
}

/* Door bits for the room: north x1, east x4, south x16, west x64, up x256,
 * down x1024; each with 1 open, 2 closed, 3 locked. */
static long door_bits(ROOM_INDEX_DATA *room)
{
    static const long weight[MAX_DIR] = {1, 4, 16, 64, 256, 1024};
    long bits = 0;
    for (int door = 0; door < MAX_DIR; ++door) {
        EXIT_DATA *exit = room->exit[door];
        if (exit == NULL || exit->to_room == NULL || !IS_SET(exit->exit_info, EX_ISDOOR))
            continue;
        bits += weight[door] * (IS_SET(exit->exit_info, EX_LOCKED) ? 3 :
                                IS_SET(exit->exit_info, EX_CLOSED) ? 2 : 1);
    }
    return bits;
}

bool mudforge_map_update(DESCRIPTOR_DATA *d, CHAR_DATA *ch, bool visible)
{
    char frame[4096];
    size_t used;
    int count, listed = 0;
    long sky, wind;

    if (d == NULL) return FALSE;
    if (d->map_range_x == 0 || d->gmcp_state != GMCP_ACTIVE) return TRUE;
    if (ch == NULL || ch->in_room == NULL) {
        /* Not in the game as a visible body: nothing to show, no stale map. */
        d->map_env_cache[0] = '\0';
        d->map_view_cache[0] = '\0';
        return TRUE;
    }

    environment(&sky, &wind);
    count = snprintf(frame, sizeof(frame),
        "%c%c%cMudForge.Map.Env {\"hour\":%ld,\"sky\":%ld,\"wind\":%ld}%c%c",
        255, 250, GMCP_OPTION, time_info.hour < 0 ? 0L : time_info.hour % 24,
        sky, wind, 255, 240);
    if (count < 0 || !send_frame(d, d->map_env_cache, sizeof(d->map_env_cache),
                                 frame, (size_t)count))
        return FALSE;

    count = snprintf(frame, sizeof(frame),
        "%c%c%cMudForge.Map.View {\"range\":[%ld,%ld],\"ents\":[",
        255, 250, GMCP_OPTION, d->map_range_x, d->map_range_y);
    if (count < 0) return FALSE;
    used = (size_t)count;
    if (visible) {
        for (CHAR_DATA *other = ch->in_room->people; other != NULL;
             other = other->next_in_room) {
            char name[385];
            if (other == ch || !can_see(ch, other)) continue;
            if (listed == MAP_MAX_ENTITIES) break;
            gmcp_text(name, PERS(other, ch));
            count = snprintf(frame + used, sizeof(frame) - used,
                "%s[%ld,%ld,%ld,%ld,\"%s\"]", listed ? "," : "",
                map_id(other), ch->in_room->vnum, entity_flags(ch, other),
                IS_NPC(other) ? other->level : 0L, name);
            if (count < 0 || (size_t)count >= sizeof(frame) - used - 64) break;
            used += (size_t)count;
            ++listed;
        }
    }
    count = snprintf(frame + used, sizeof(frame) - used, "]");
    if (count < 0 || (size_t)count >= sizeof(frame) - used) return FALSE;
    used += (size_t)count;
    if (visible) {
        long bits = door_bits(ch->in_room);
        if (bits != 0) {
            count = snprintf(frame + used, sizeof(frame) - used,
                             ",\"doors\":[[%ld,%ld]]", ch->in_room->vnum, bits);
            if (count < 0 || (size_t)count >= sizeof(frame) - used) return FALSE;
            used += (size_t)count;
        }
    }
    count = snprintf(frame + used, sizeof(frame) - used, "}%c%c", 255, 240);
    if (count < 0 || (size_t)count >= sizeof(frame) - used) return FALSE;
    used += (size_t)count;
    return send_frame(d, d->map_view_cache, sizeof(d->map_view_cache), frame, used);
}
