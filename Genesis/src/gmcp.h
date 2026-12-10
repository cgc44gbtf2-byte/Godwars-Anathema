#ifndef ANATHEMA_GMCP_H
#define ANATHEMA_GMCP_H
/* Include merc.h first. Descriptor-local state, never player-save data. */
#define GMCP_OPTION 201
#define GMCP_CACHE_SIZE 2048
enum { GMCP_NEW, GMCP_OFFERED, GMCP_ACTIVE, GMCP_DISABLED };
bool gmcp_offer(DESCRIPTOR_DATA *d);
void gmcp_negotiate(DESCRIPTOR_DATA *d, bool enable);
bool gmcp_update(DESCRIPTOR_DATA *d);
bool gmcp_recover(DESCRIPTOR_DATA *d);
/* A complete client subnegotiation for option 201 (without IAC SB 201/IAC SE). */
void gmcp_receive(DESCRIPTOR_DATA *d, const unsigned char *data, size_t length);
/* JSON-escaped, colour-stripped, bounded text (64 source bytes). */
void gmcp_text(char out[385], const char *text);
/* MudForge graphical map feed (mudforge_map.c). */
void mudforge_map_request(DESCRIPTOR_DATA *d, long x, long y);
bool mudforge_map_update(DESCRIPTOR_DATA *d, CHAR_DATA *ch, bool visible);
#endif
