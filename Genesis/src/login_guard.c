/* Connection admission and login throttling.
 *
 * Connections are identified by numeric IP only: a reverse DNS lookup blocks
 * the single-threaded game loop (anyone controlling a slow name server could
 * freeze the game) and the returned name is chosen by whoever controls that
 * address's DNS, so it is no basis for bans. */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include "merc.h"
#include "login_guard.h"

bool write_to_descriptor(long desc, char *txt, long length);

#define LOGIN_TRACKED 128

typedef struct
{
    char   ip[64];
    long   failures;
    time_t window_start;
    time_t locked_until;
    time_t last_seen;
} LOGIN_RECORD;

static LOGIN_RECORD records[LOGIN_TRACKED];

void login_guard_reset(void)
{
    memset(records, 0, sizeof(records));
}

bool login_ban_matches(const char *ban, const char *ip)
{
    size_t length;

    if (ban == NULL || ip == NULL || ban[0] == '\0')
        return FALSE;
    length = strlen(ban);
    if (strncmp(ban, ip, length) != 0)
        return FALSE;
    /* "10.1.2" covers 10.1.2.x but not 10.1.20.x; "10.1.2." likewise. */
    return ip[length] == '\0' || ip[length] == '.' || ban[length - 1] == '.';
}

static bool login_state(const DESCRIPTOR_DATA *d)
{
    return !descriptor_is_in_game(d) && d->connected != CON_COPYOVER_RECOVER;
}

bool login_admit(const char *ip)
{
    DESCRIPTOR_DATA *d;
    int pending = 0;

    if (ip == NULL)
        return FALSE;
    for (d = descriptor_list; d != NULL; d = d->next)
        if (login_state(d) && d->host != NULL && !strcmp(d->host, ip))
            ++pending;
    return pending < LOGIN_PENDING_PER_HOST;
}

static LOGIN_RECORD *record_for(const char *ip, bool create, time_t now)
{
    LOGIN_RECORD *oldest = &records[0];

    for (size_t i = 0; i < LOGIN_TRACKED; ++i)
    {
        if (records[i].ip[0] != '\0' && !strcmp(records[i].ip, ip))
            return &records[i];
        if (records[i].last_seen < oldest->last_seen)
            oldest = &records[i];
    }
    if (!create)
        return NULL;
    /* Reuse the least recently seen slot; memory stays bounded. */
    memset(oldest, 0, sizeof(*oldest));
    snprintf(oldest->ip, sizeof(oldest->ip), "%s", ip);
    oldest->window_start = now;
    oldest->last_seen = now;
    return oldest;
}

bool login_locked(const char *ip, time_t now)
{
    LOGIN_RECORD *r;

    if (ip == NULL || (r = record_for(ip, FALSE, now)) == NULL)
        return FALSE;
    return r->locked_until > now;
}

void login_failed(const char *ip, time_t now)
{
    LOGIN_RECORD *r;

    if (ip == NULL || (r = record_for(ip, TRUE, now)) == NULL)
        return;
    r->last_seen = now;
    if (now - r->window_start > LOGIN_FAILURE_WINDOW)
    {
        r->window_start = now;
        r->failures = 0;
    }
    if (++r->failures >= LOGIN_FAILURE_LIMIT)
    {
        char buf[MAX_STRING_LENGTH];
        r->locked_until = now + LOGIN_LOCKOUT_SECONDS;
        r->failures = 0;
        r->window_start = now;
        snprintf(buf, sizeof(buf), "Login lockout: %s after %d wrong passwords.",
                 ip, LOGIN_FAILURE_LIMIT);
        log_string(buf);
    }
}

void login_succeeded(const char *ip)
{
    LOGIN_RECORD *r;

    /* Locked addresses never reach a password check, so this clears only
     * an unlocked address's count. */
    if (ip != NULL && (r = record_for(ip, FALSE, 0)) != NULL)
        memset(r, 0, sizeof(*r));
}

void login_expire_idle(time_t now)
{
    DESCRIPTOR_DATA *d, *d_next_local;

    for (d = descriptor_list; d != NULL; d = d_next_local)
    {
        d_next_local = d->next;
        if (!login_state(d) || now - d->login_activity < LOGIN_IDLE_SECONDS)
            continue;
        write_to_descriptor(d->descriptor, (char *)"\n\rLogin timed out.\n\r", 0);
        d->outtop = 0;
        close_socket(d);
    }
}
