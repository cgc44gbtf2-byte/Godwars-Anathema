#ifndef ANATHEMA_COMMAND_GROUPS_H
#define ANATHEMA_COMMAND_GROUPS_H
/* Categories of interp.c commands for listings and help (command_groups.c). */
typedef struct command_group_info {
    const char *name;
    long parent;          /* the class whose group this is, or CLASS_NONE */
} COMMAND_GROUP_INFO;

enum {
    COMMAND_GROUP_MOVEMENT,
    COMMAND_GROUP_INFORMATION,
    COMMAND_GROUP_COMMUNICATION,
    COMMAND_GROUP_OBJECTS,
    COMMAND_GROUP_COMBAT,
    COMMAND_GROUP_CHARACTER,
    COMMAND_GROUP_GROUP_AND_SOCIAL,
    COMMAND_GROUP_CONFIGURATION,
    COMMAND_GROUP_ACCOUNT,
    COMMAND_GROUP_CLAN,
    COMMAND_GROUP_HYBRID,
    COMMAND_GROUP_SHARED_SENSES,
    COMMAND_GROUP_VAMPIRE,
    COMMAND_GROUP_WEREWOLF,
    COMMAND_GROUP_MAGE,
    COMMAND_GROUP_SORCERER,
    COMMAND_GROUP_HIGHLANDER,
    COMMAND_GROUP_DROW,
    COMMAND_GROUP_NINJA,
    COMMAND_GROUP_DRAGON,
    COMMAND_GROUP_MONK,
    COMMAND_GROUP_ELEMENTALIST,
    COMMAND_GROUP_BUILDING,
    COMMAND_GROUP_STAFF,
    COMMAND_GROUP_HIDDEN,
    COMMAND_GROUP_FAE,
    COMMAND_GROUP_COUNT
};

extern const COMMAND_GROUP_INFO command_group_info[COMMAND_GROUP_COUNT];
/* The group of a command-table name, or -1 if the table misses it. */
int command_group_of(const char *name);
/* A group named (or abbreviated) by a player, or -1. */
int command_group_lookup(const char *name);
int command_group_visible(struct char_data *ch, int group);
#endif
