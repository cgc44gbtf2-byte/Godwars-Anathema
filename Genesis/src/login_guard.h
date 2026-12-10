#ifndef ANATHEMA_LOGIN_GUARD_H
#define ANATHEMA_LOGIN_GUARD_H
/* Connection admission and login throttling, keyed by numeric IP address. */
#include <time.h>

#define LOGIN_PENDING_PER_HOST  4    /* Simultaneous connections still logging in. */
#define LOGIN_IDLE_SECONDS      180  /* A login prompt left this long is closed. */
#define LOGIN_FAILURE_LIMIT     5    /* Wrong passwords before a lockout... */
#define LOGIN_FAILURE_WINDOW    600  /* ...counted over this many seconds. */
#define LOGIN_LOCKOUT_SECONDS   600  /* How long the address is then refused. */

struct descriptor_data;

/* TRUE when 'ban' (a numeric address or subnet prefix) covers 'ip'. */
bool login_ban_matches(const char *ban, const char *ip);
/* TRUE when a new connection from 'ip' may start logging in. */
bool login_admit(const char *ip);
/* TRUE while 'ip' is locked out after repeated wrong passwords. */
bool login_locked(const char *ip, time_t now);
void login_failed(const char *ip, time_t now);
void login_succeeded(const char *ip);
/* Close connections left idle at a login prompt. */
void login_expire_idle(time_t now);
/* Forget all failure records (tests and reloads). */
void login_guard_reset(void);
#endif
