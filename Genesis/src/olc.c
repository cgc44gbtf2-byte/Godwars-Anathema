/***************************************************************************
 *  God Wars Mud improvements copyright (C) 1994, 1995, 1996 by Richard    *
 *  Woolcock.  This mud is NOT to be copied in whole or in part, or to be  *
 *  run without the permission of Richard Woolcock.  Nobody else has       *
 *  permission to authorise the use of this code.                          *
 ***************************************************************************/

#if defined(macintosh)
#include <types.h>
#else
#include <sys/types.h>
#endif
#include <ctype.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <stdint.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include "merc.h"
#include "atomic_save.h"
#include "file_io.h"

#define         SEX_NONE        4
#define         ROOM_NONE       0
#define         EX_NONE         0
#define         ITEM_NONE       0
#define         EXTRA_NONE      0
#define         ITEM_WEAR_NONE  0
#define         ACT_NONE        0
#define         AFFECT_NONE     0

/*
 * Local Functions
 */

void	do_ashow		args( ( CHAR_DATA *ch, char *argument ) );
void	do_mshow		args( ( CHAR_DATA *ch, char *argument ) );
void	do_oshow		args( ( CHAR_DATA *ch, char *argument ) );
void	do_rshow		args( ( CHAR_DATA *ch, char *argument ) );


#define SKILLSN(sn) (sn != -1 ? skill_table[sn].slot : 0)
#define IS_BUILDER(ch, Area)	olc_is_builder( (ch), (Area) )


AREA_DATA		*	area_free;
extern EXTRA_DESCR_DATA	*	extra_descr_free;
EXIT_DATA		*	exit_free;
ROOM_INDEX_DATA		*	room_index_free;
OBJ_INDEX_DATA		*	obj_index_free;
SHOP_DATA		*	shop_free;
MOB_INDEX_DATA		*	mob_index_free;
RESET_DATA		*	reset_free;



/*
 * Memory Recycling
 */
RESET_DATA *new_reset_data( void )
{
    RESET_DATA *pReset;

    if ( reset_free == NULL )
    {
        pReset          =   alloc_perm( sizeof(*pReset) );
        top_reset++;
    }
    else
    {
        pReset          =   reset_free;
        reset_free      =   reset_free->next;
    }

    pReset->next        =   NULL;
    pReset->command     =   'X';
    pReset->arg1        =   0;
    pReset->arg2        =   0;
    pReset->arg3        =   0;

    return pReset;
}



void free_reset_data( RESET_DATA *pReset )
{
    pReset->next            = reset_free;
    reset_free              = pReset;
    return;
}



AREA_DATA *new_area( void )
{
    AREA_DATA *pArea;
    char buf[MAX_INPUT_LENGTH];

    if ( area_free == NULL )
    {
        pArea   =   alloc_perm( sizeof(*pArea) );
        top_area++;
    }
    else
    {
        pArea       =   area_free;
        area_free   =   area_free->next;
    }

    pArea->next             =   NULL;
    pArea->reset_first      =   NULL;
    pArea->reset_last       =   NULL;
    pArea->name             =   str_dup( "New area" );
    pArea->area_flags       =   AREA_ADDED;
    pArea->builders         =   str_dup( "None" );
    pArea->lvnum            =   0;
    pArea->uvnum            =   0;
    pArea->age              =   0;
    pArea->nplayer          =   0;
    pArea->vnum             =   top_area-1;
    snprintf( buf, sizeof(buf), "area%li.are", pArea->vnum );
    pArea->filename         =   str_dup( buf );

    return pArea;
}



void free_area( AREA_DATA *pArea )
{
    RESET_DATA *pReset, *pNext;

    free_string( pArea->name );
    free_string( pArea->filename );
    free_string( pArea->builders );

    /* free_* relinks the node, so read the next pointer first. */
    for ( pReset = pArea->reset_first; pReset != NULL; pReset = pNext )
    {
        pNext = pReset->next;
        free_reset_data( pReset );
    }
    pArea->reset_first  =   NULL;
    pArea->reset_last   =   NULL;

    pArea->next         =   area_free;
    area_free           =   pArea;
    return;
}



EXIT_DATA *new_exit( void )
{
    EXIT_DATA *pExit;

    if ( exit_free == NULL )
    {
        pExit           =   alloc_perm( sizeof(*pExit) );
        top_exit++;
    }
    else
    {
        pExit           =   exit_free;
        exit_free       =   exit_free->next;
    }

    pExit->to_room      =   NULL;
    pExit->next         =   NULL;
    pExit->vnum         =   0;
    pExit->exit_info    =   0;
    pExit->key          =   0;
    pExit->keyword      =   str_dup("");
    pExit->description  =   str_dup("");
    pExit->rs_flags     =   0;

    return pExit;
}



void free_exit( EXIT_DATA *pExit )
{
    free_string( pExit->keyword );
    free_string( pExit->description );

    pExit->next         =   exit_free;
    exit_free           =   pExit;
    return;
}



EXTRA_DESCR_DATA *new_extra_descr( void )
{
    EXTRA_DESCR_DATA *pExtra;

    if ( extra_descr_free == NULL )
    {
        pExtra              =   alloc_perm( sizeof(*pExtra) );
        top_ed++;
    }
    else
    {
        pExtra              =   extra_descr_free;
        extra_descr_free    =   extra_descr_free->next;
    }

    pExtra->keyword         =   NULL;
    pExtra->description     =   NULL;
    pExtra->next            =   NULL;

    return pExtra;
}



void free_extra_descr( EXTRA_DESCR_DATA *pExtra )
{
    free_string( pExtra->keyword );
    free_string( pExtra->description );

    pExtra->next        =   extra_descr_free;
    extra_descr_free    =   pExtra;
    return;
}



ROOM_INDEX_DATA *new_room_index( void )
{
    ROOM_INDEX_DATA *pRoom;
    int door;

    if ( room_index_free == NULL )
    {
        pRoom           =   alloc_perm( sizeof(*pRoom) );
        top_room++;
    }
    else
    {
        pRoom           =   room_index_free;
        room_index_free =   room_index_free->next;
    }

    pRoom->next             =   NULL;
    pRoom->people           =   NULL;
    pRoom->contents         =   NULL;
    pRoom->extra_descr      =   NULL;
    pRoom->area             =   NULL;

    for ( door=0; door < MAX_DIR; door++ )
        pRoom->exit[door]   =   NULL;

    pRoom->name             =   &str_empty[0];
    pRoom->description      =   &str_empty[0];
    pRoom->vnum             =   0;
    pRoom->room_flags       =   0;
    pRoom->light            =   0;
    pRoom->sector_type      =   0;
    return pRoom;
}



void free_room_index( ROOM_INDEX_DATA *pRoom )
{
    int door;
    EXTRA_DESCR_DATA *pExtra, *pNext;

    free_string( pRoom->name );
    free_string( pRoom->description );

    for ( door = 0; door < MAX_DIR; door++ )
    {
        if ( pRoom->exit[door] != NULL )
            free_exit( pRoom->exit[door] );
        pRoom->exit[door] = NULL;
    }

    for ( pExtra = pRoom->extra_descr; pExtra != NULL; pExtra = pNext )
    {
        pNext = pExtra->next;
        free_extra_descr( pExtra );
    }
    pRoom->extra_descr = NULL;

    pRoom->next     =   room_index_free;
    room_index_free =   pRoom;
    return;
}



AFFECT_DATA *new_affect( void )
{
    AFFECT_DATA *pAf;

    if ( affect_free == NULL )
    {
        pAf             =   alloc_perm( sizeof(*pAf) );
        top_affect++;
    }
    else
    {
        pAf             =   affect_free;
        affect_free     =   affect_free->next;
    }

    pAf->next       =   NULL;
    pAf->location   =   0;
    pAf->modifier   =   0;
    pAf->type       =   0;
    pAf->duration   =   0;
    pAf->bitvector  =   0;

    return pAf;
}



void free_affect( AFFECT_DATA* pAf )
{
    pAf->next           = affect_free;
    affect_free         = pAf;
    return;
}



SHOP_DATA *new_shop( void )
{
    SHOP_DATA *pShop;
    int buy;

    if ( shop_free == NULL )
    {
        pShop           =   alloc_perm( sizeof(*pShop) );
        top_shop++;
    }
    else
    {
        pShop           =   shop_free;
        shop_free       =   shop_free->next;
    }

    pShop->next         =   NULL;
    pShop->keeper       =   0;

    for ( buy=0; buy<MAX_TRADE; buy++ )
        pShop->buy_type[buy]    =   ITEM_NONE;

    pShop->profit_buy   =   100;
    pShop->profit_sell  =   100;
    pShop->open_hour    =   0;
    pShop->close_hour   =   23;

    return pShop;
}



void free_shop( SHOP_DATA *pShop )
{
    pShop->next = shop_free;
    shop_free   = pShop;
    return;
}



OBJ_INDEX_DATA *new_obj_index( void )
{
    OBJ_INDEX_DATA *pObj;
    int value;

    if ( obj_index_free == NULL )
    {
        pObj           =   alloc_perm( sizeof(*pObj) );
        top_obj_index++;
    }
    else
    {
        pObj            =   obj_index_free;
        obj_index_free  =   obj_index_free->next;
    }

    pObj->next          =   NULL;
    pObj->extra_descr   =   NULL;
    pObj->affected      =   NULL;
    pObj->area          =   NULL;
    pObj->name          =   str_dup( "no name" );
    pObj->short_descr   =   str_dup( "(no short description)" );
    pObj->description   =   str_dup( "(no description)" );
    pObj->vnum          =   0;
    pObj->item_type     =   ITEM_TRASH;
    pObj->extra_flags   =   0;
    pObj->wear_flags    =   0;
    pObj->count         =   0;
    pObj->weight        =   0;
    pObj->cost          =   0;
    for ( value=0; value<4; value++ )
        pObj->value[value]  =   0;

    return pObj;
}



void free_obj_index( OBJ_INDEX_DATA *pObj )
{
    EXTRA_DESCR_DATA *pExtra, *pNextExtra;
    AFFECT_DATA *pAf, *pNextAf;

    free_string( pObj->name );
    free_string( pObj->short_descr );
    free_string( pObj->description );

    for ( pAf = pObj->affected; pAf != NULL; pAf = pNextAf )
    {
        pNextAf = pAf->next;
        free_affect( pAf );
    }
    pObj->affected = NULL;

    for ( pExtra = pObj->extra_descr; pExtra != NULL; pExtra = pNextExtra )
    {
        pNextExtra = pExtra->next;
        free_extra_descr( pExtra );
    }
    pObj->extra_descr = NULL;

    pObj->next              = obj_index_free;
    obj_index_free          = pObj;
    return;
}



MOB_INDEX_DATA *new_mob_index( void )
{
    MOB_INDEX_DATA *pMob;

    if ( mob_index_free == NULL )
    {
        pMob           =   alloc_perm( sizeof(*pMob) );
        top_mob_index++;
    }
    else
    {
        pMob            =   mob_index_free;
        mob_index_free  =   mob_index_free->next;
    }

    pMob->next          =   NULL;
    pMob->spec_fun      =   NULL;
    pMob->spec_name     =   NULL;
    pMob->pShop         =   NULL;
    pMob->area          =   NULL;
    pMob->player_name   =   str_dup( "no name" );
    pMob->short_descr   =   str_dup( "(no short description)" );
    pMob->long_descr    =   str_dup( "(no long description)" );
    pMob->description   =   str_dup( "" );
    pMob->vnum          =   0;
    pMob->count         =   0;
    pMob->sex           =   0;
    pMob->level         =   0;
    pMob->act           =   1;	/* NPC */
    pMob->affected_by   =   0;

    return pMob;
}



void free_mob_index( MOB_INDEX_DATA *pMob )
{
    free_string( pMob->player_name );
    free_string( pMob->short_descr );
    free_string( pMob->long_descr );
    free_string( pMob->description );
    if ( pMob->spec_name != NULL )
        free_string( pMob->spec_name );
    pMob->spec_name = NULL;

    if ( pMob->pShop != NULL )
        free_shop( pMob->pShop );
    pMob->pShop = NULL;

    pMob->next              = mob_index_free;
    mob_index_free          = pMob;
    return;
}



/*
 * End Memory Recycling
 */



AREA_DATA *get_area_data( int vnum )
{
    AREA_DATA *pArea;

    for (pArea = area_first; pArea != NULL; pArea = pArea->next )
    {
        if (pArea->vnum == vnum)
            return pArea;
    }

    return NULL;
}



AREA_DATA *get_vnum_area( int vnum )
{
    AREA_DATA *pArea;

    for ( pArea = area_first; pArea != NULL; pArea = pArea->next )
    {
        if ( vnum >= pArea->lvnum
          && vnum <= pArea->uvnum )
            return pArea;
    }

    return NULL;
}



char *area_bit_name( int area_flags )
{
    static char buf[512];

    buf[0] = '\0';
    if ( area_flags & AREA_CHANGED      )   strcat( buf, " CHANGED" );
        else                                strcat( buf, " changed" );
    if ( area_flags & AREA_ADDED        )   strcat( buf, " ADDED" );
        else                                strcat( buf, " added" );
    return buf+1;
}



int get_area_flags_number( char *argument )
{
    if ( !str_cmp( argument, "changed" ) )      return AREA_CHANGED;
    if ( !str_cmp( argument, "added" ) )        return AREA_ADDED;
    return AREA_NONE;
}



/*
 * Builder permissions and shared editor helpers.
 */

/* A builder list is space-separated names. Match whole names only: the old
 * substring test let "Al" build in an area that lists "Alice". */
bool olc_is_builder( CHAR_DATA *ch, AREA_DATA *pArea )
{
    if ( ch == NULL || pArea == NULL || IS_NPC(ch) )
        return FALSE;
    if ( IS_IMM(ch) )
        return TRUE;
    if ( pArea->builders == NULL || ch->name == NULL )
        return FALSE;
    return is_name( ch->name, pArea->builders ) || is_name( "All", pArea->builders );
}

static bool olc_check_builder( CHAR_DATA *ch, AREA_DATA *pArea, const char *who )
{
    char buf[MAX_INPUT_LENGTH];

    if ( pArea == NULL )
    {
        snprintf( buf, sizeof(buf), "%s:  That vnum is not assigned an area.\n\r", who );
        send_to_char( buf, ch );
        return FALSE;
    }
    if ( !IS_BUILDER( ch, pArea ) )
    {
        snprintf( buf, sizeof(buf), "%s:  You cannot build in that area.\n\r", who );
        send_to_char( buf, ch );
        return FALSE;
    }
    return TRUE;
}

/* Editors keep state on the descriptor; switched or forced characters have none. */
static bool olc_has_desc( CHAR_DATA *ch )
{
    return ch != NULL && !IS_NPC(ch) && ch->desc != NULL && ch->desc->character == ch;
}

static void olc_finish( CHAR_DATA *ch )
{
    ch->desc->pEdit = NULL;
    ch->desc->connected = CON_PLAYING;
}

static bool olc_read_vnum( const char *arg, long *value )
{
    if ( arg == NULL || arg[0] == '\0' || !is_number( (char *)arg ) )
        return FALSE;
    *value = atol( arg );
    return *value > 0;
}

/* TRUE when [lo, hi] overlaps no other area's range. */
static bool olc_range_free( AREA_DATA *self, long lo, long hi )
{
    AREA_DATA *pArea;

    for ( pArea = area_first; pArea != NULL; pArea = pArea->next )
    {
        if ( pArea == self || ( pArea->lvnum == 0 && pArea->uvnum == 0 ) )
            continue;
        if ( lo <= pArea->uvnum && pArea->lvnum <= hi )
            return FALSE;
    }
    return TRUE;
}

static AREA_DATA *olc_create_area( void )
{
    AREA_DATA *pArea = new_area();

    if ( area_first == NULL )
        area_first = pArea;
    else
    {
        AREA_DATA *pLast = area_last;
        if ( pLast == NULL )
            for ( pLast = area_first; pLast->next != NULL; pLast = pLast->next )
                ;
        pLast->next = pArea;
    }
    area_last = pArea;
    SET_BIT( pArea->area_flags, AREA_ADDED | AREA_CHANGED );
    return pArea;
}

static ROOM_INDEX_DATA *olc_create_room( CHAR_DATA *ch, const char *arg )
{
    ROOM_INDEX_DATA *pRoom;
    AREA_DATA *pArea;
    long value, iHash;

    if ( !olc_read_vnum( arg, &value ) )
    {
        send_to_char( "Syntax:  create [vnum]\n\r", ch );
        return NULL;
    }
    pArea = get_vnum_area( value );
    if ( !olc_check_builder( ch, pArea, "REdit" ) )
        return NULL;
    if ( get_room_index( value ) != NULL )
    {
        send_to_char( "REdit:  Room vnum already exists.\n\r", ch );
        return NULL;
    }

    pRoom                   = new_room_index();
    pRoom->area             = pArea;
    pRoom->vnum             = value;
    if ( value > top_vnum_room ) top_vnum_room = value;
    iHash                   = value % MAX_KEY_HASH;
    pRoom->next             = room_index_hash[iHash];
    room_index_hash[iHash]  = pRoom;
    SET_BIT( pArea->area_flags, AREA_CHANGED );
    return pRoom;
}

static OBJ_INDEX_DATA *olc_create_obj( CHAR_DATA *ch, const char *arg )
{
    OBJ_INDEX_DATA *pObj;
    AREA_DATA *pArea;
    long value, iHash;

    if ( !olc_read_vnum( arg, &value ) )
    {
        send_to_char( "Syntax:  oedit create [vnum]\n\r", ch );
        return NULL;
    }
    pArea = get_vnum_area( value );
    if ( !olc_check_builder( ch, pArea, "OEdit" ) )
        return NULL;
    if ( get_obj_index( value ) != NULL )
    {
        send_to_char( "OEdit:  Object vnum already exists.\n\r", ch );
        return NULL;
    }

    pObj                    = new_obj_index();
    pObj->vnum              = value;
    pObj->area              = pArea;
    if ( value > top_vnum_obj ) top_vnum_obj = value;
    iHash                   = value % MAX_KEY_HASH;
    pObj->next              = obj_index_hash[iHash];
    obj_index_hash[iHash]   = pObj;
    SET_BIT( pArea->area_flags, AREA_CHANGED );
    return pObj;
}

static MOB_INDEX_DATA *olc_create_mob( CHAR_DATA *ch, const char *arg )
{
    MOB_INDEX_DATA *pMob;
    AREA_DATA *pArea;
    long value, iHash;

    if ( !olc_read_vnum( arg, &value ) )
    {
        send_to_char( "Syntax:  medit create [vnum]\n\r", ch );
        return NULL;
    }
    pArea = get_vnum_area( value );
    if ( !olc_check_builder( ch, pArea, "MEdit" ) )
        return NULL;
    if ( get_mob_index( value ) != NULL )
    {
        send_to_char( "MEdit:  Mobile vnum already exists.\n\r", ch );
        return NULL;
    }

    pMob                    = new_mob_index();
    pMob->vnum              = value;
    pMob->area              = pArea;
    pMob->act               = ACT_IS_NPC;
    if ( value > top_vnum_mob ) top_vnum_mob = value;
    iHash                   = value % MAX_KEY_HASH;
    pMob->next              = mob_index_hash[iHash];
    mob_index_hash[iHash]   = pMob;
    SET_BIT( pArea->area_flags, AREA_CHANGED );
    return pMob;
}

static EXTRA_DESCR_DATA *olc_find_extra( EXTRA_DESCR_DATA *list, char *keyword,
                                         EXTRA_DESCR_DATA **previous )
{
    EXTRA_DESCR_DATA *ed, *ped = NULL;

    for ( ed = list; ed != NULL; ped = ed, ed = ed->next )
        if ( is_name( keyword, ed->keyword ) )
            break;
    if ( previous != NULL )
        *previous = ped;
    return ed;
}

/* "ed add|edit|append|delete|format <keyword>" for rooms and objects. */
static void olc_edit_extra( CHAR_DATA *ch, EXTRA_DESCR_DATA **list, char *argument,
                            AREA_DATA *pArea, const char *who )
{
    char cmd[MAX_INPUT_LENGTH];
    char buf[MAX_INPUT_LENGTH];
    EXTRA_DESCR_DATA *ed, *ped;

    argument = one_argument( argument, cmd );
    if ( cmd[0] == '\0' || argument[0] == '\0' )
    {
        send_to_char( "Syntax:  ed add [keyword]\n\r", ch );
        send_to_char( "         ed edit [keyword]\n\r", ch );
        send_to_char( "         ed append [keyword]\n\r", ch );
        send_to_char( "         ed delete [keyword]\n\r", ch );
        send_to_char( "         ed format [keyword]\n\r", ch );
        return;
    }

    if ( !str_cmp( cmd, "add" ) )
    {
        ed              = new_extra_descr();
        ed->keyword     = str_dup( argument );
        ed->description = str_dup( "" );
        ed->next        = *list;
        *list           = ed;
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        string_append( ch, &ed->description );
        return;
    }

    if ( ( ed = olc_find_extra( *list, argument, &ped ) ) == NULL )
    {
        snprintf( buf, sizeof(buf), "%s:  Extra description keyword not found.\n\r", who );
        send_to_char( buf, ch );
        return;
    }

    if ( !str_cmp( cmd, "edit" ) || !str_cmp( cmd, "append" ) )
    {
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        string_append( ch, &ed->description );
        return;
    }

    if ( !str_cmp( cmd, "delete" ) )
    {
        if ( ped == NULL )
            *list = ed->next;
        else
            ped->next = ed->next;
        free_extra_descr( ed );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Extra description deleted.\n\r", ch );
        return;
    }

    if ( !str_cmp( cmd, "format" ) )
    {
        ed->description = format_string( ed->description );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Extra description formatted.\n\r", ch );
        return;
    }

    send_to_char( "Syntax:  ed [add|edit|append|delete|format] [keyword]\n\r", ch );
}

/* "desc" opens the line editor; "desc +" appends (the same editor). */
static void olc_edit_desc( CHAR_DATA *ch, char **text, const char *arg, AREA_DATA *pArea )
{
    if ( arg[0] == '\0' || arg[0] == '+' )
    {
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        string_append( ch, text );
        return;
    }
    send_to_char( "Syntax:  desc    - line edit\n\r", ch );
    send_to_char( "         desc +  - line append\n\r", ch );
}

static void olc_set_string( char **field, const char *value )
{
    free_string( *field );
    *field = str_dup( value );
}



void aedit( CHAR_DATA *ch, char *argument )
{
    AREA_DATA *pArea;
    char arg[MAX_STRING_LENGTH];
    char arg1[MAX_STRING_LENGTH];
    char arg2[MAX_STRING_LENGTH];
    char buf [MAX_STRING_LENGTH];
    long value;

    if ( !olc_has_desc( ch ) ) return;
    pArea = (AREA_DATA *)ch->desc->pEdit;
    if ( pArea == NULL )
    {
        olc_finish( ch );
        return;
    }
    strcpy( arg, argument );
    smash_tilde( argument );
    argument = one_argument( argument, arg1 );
    strcpy( arg2, argument );

    if ( !str_cmp( arg1, "show" ) || arg_count( arg ) == 0 )
    {
        snprintf( buf, sizeof(buf), "%li", pArea->vnum );
        do_ashow( ch, buf );
        return;
    }

    if ( !str_cmp( arg1, "done" ) )
    {
        olc_finish( ch );
        return;
    }

    if ( !str_cmp( arg1, "?" ) )
    {
        do_help( ch, "aedit" );
        return;
    }

    if ( !str_cmp( arg1, "create" ) )
    {
        pArea = olc_create_area();
        ch->desc->pEdit = (void *)pArea;
        send_to_char( "Area Created.\n\r", ch );
        return;
    }

    if ( !IS_BUILDER( ch, pArea ) )
    {
        send_to_char( "AEdit:  You cannot build in this area.\n\r", ch );
        return;
    }

    if ( ( value = get_area_flags_number( arg1 ) ) != AREA_NONE )
    {
        TOGGLE_BIT( pArea->area_flags, value );
        send_to_char( "Flag toggled.\n\r", ch );
        return;
    }

    if ( !str_cmp( arg1, "name" ) )
    {
        if ( arg2[0] == '\0' )
        {
            send_to_char( "Syntax:   name [$name]\n\r", ch );
            return;
        }
        olc_set_string( &pArea->name, arg2 );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Name set.\n\r", ch );
        return;
    }

    if ( !str_cmp( arg1, "filename" ) || !str_cmp( arg1, "file" ) )
    {
        AREA_DATA *pOther;

        if ( arg2[0] == '\0' )
        {
            send_to_char( "Syntax:  filename [$file]\n\r", ch );
            send_to_char( "or       file     [$file]\n\r", ch );
            return;
        }
        /* Checked again at save time; refusing here tells the builder now. */
        if ( !atomic_save_area_name_valid( arg2 ) )
        {
            send_to_char( "AEdit:  Use letters, digits, - or _ and end with .are.\n\r", ch );
            return;
        }
        for ( pOther = area_first; pOther != NULL; pOther = pOther->next )
        {
            if ( pOther != pArea && pOther->filename != NULL
              && !str_cmp( pOther->filename, arg2 ) )
            {
                send_to_char( "AEdit:  Another area already uses that file.\n\r", ch );
                return;
            }
        }
        olc_set_string( &pArea->filename, arg2 );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Filename set.\n\r", ch );
        return;
    }

    if ( !str_cmp( arg1, "age" ) )
    {
        if ( arg2[0] == '\0' || !is_number( arg2 ) )
        {
            send_to_char( "Syntax:  age [##age]\n\r", ch );
            return;
        }
        pArea->age = atoi( arg2 );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Age set.\n\r", ch );
        return;
    }

    if ( !str_cmp( arg1, "builder" ) )
    {
        char name[MAX_INPUT_LENGTH];
        char word[MAX_INPUT_LENGTH];
        char *rest;
        bool removed = FALSE;

        one_argument( argument, name );
        if ( name[0] == '\0' )
        {
            send_to_char( "Syntax:  builder [$name]\n\r", ch );
            return;
        }
        name[0] = UPPER( name[0] );

        /* Rebuild the list word by word: toggling removes an exact name only. */
        buf[0] = '\0';
        for ( rest = pArea->builders; ; )
        {
            rest = one_argument( rest, word );
            if ( word[0] == '\0' )
                break;
            if ( !str_cmp( word, name ) )
            {
                removed = TRUE;
                continue;
            }
            if ( !str_cmp( word, "None" ) )
                continue;
            word[0] = UPPER( word[0] );
            if ( strlen( buf ) + strlen( word ) + 2 >= sizeof(buf) )
                break;
            if ( buf[0] != '\0' )
                strcat( buf, " " );
            strcat( buf, word );
        }
        if ( !removed )
        {
            if ( strlen( buf ) + strlen( name ) + 2 >= MAX_INPUT_LENGTH )
            {
                send_to_char( "AEdit:  The builder list is full.\n\r", ch );
                return;
            }
            if ( buf[0] != '\0' )
                strcat( buf, " " );
            strcat( buf, name );
        }
        olc_set_string( &pArea->builders, buf[0] != '\0' ? buf : "None" );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( removed ? "Builder removed.\n\r" : "Builder added.\n\r", ch );
        return;
    }

    if ( !str_cmp( arg1, "lvnum" ) || !str_cmp( arg1, "uvnum" ) || !str_cmp( arg1, "vnum" ) )
    {
        char low[MAX_INPUT_LENGTH], high[MAX_INPUT_LENGTH];
        long lo = pArea->lvnum, hi = pArea->uvnum;

        argument = one_argument( argument, low );
        one_argument( argument, high );
        if ( !str_cmp( arg1, "vnum" ) )
        {
            if ( !olc_read_vnum( low, &lo ) || !olc_read_vnum( high, &hi ) )
            {
                send_to_char( "Syntax:  vnum [##lower] [##upper]\n\r", ch );
                return;
            }
        }
        else if ( !olc_read_vnum( low, !str_cmp( arg1, "lvnum" ) ? &lo : &hi ) )
        {
            send_to_char( !str_cmp( arg1, "lvnum" ) ? "Syntax:  lvnum [##lower]\n\r"
                                                    : "Syntax:  uvnum [##upper]\n\r", ch );
            return;
        }

        /* A new area starts at 0-0; setting one end fills the other. */
        if ( lo == 0 ) lo = hi;
        if ( hi == 0 ) hi = lo;
        if ( lo > hi )
        {
            send_to_char( "AEdit:  The lower vnum must not exceed the upper vnum.\n\r", ch );
            return;
        }
        if ( !olc_range_free( pArea, lo, hi ) )
        {
            send_to_char( "AEdit:  Vnum range already assigned.\n\r", ch );
            return;
        }
        pArea->lvnum = lo;
        pArea->uvnum = hi;
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        snprintf( buf, sizeof(buf), "Vnums set: %li-%li.\n\r", lo, hi );
        send_to_char( buf, ch );
        return;
    }

    interpret( ch, arg );
    return;
}



int get_direction_number( char *arg )
{
    if ( !str_cmp( arg, "n" ) || !str_cmp( arg, "north" ) ) return DIR_NORTH;
    if ( !str_cmp( arg, "e" ) || !str_cmp( arg, "east"  ) ) return DIR_EAST;
    if ( !str_cmp( arg, "s" ) || !str_cmp( arg, "south" ) ) return DIR_SOUTH;
    if ( !str_cmp( arg, "w" ) || !str_cmp( arg, "west"  ) ) return DIR_WEST;
    if ( !str_cmp( arg, "u" ) || !str_cmp( arg, "up"    ) ) return DIR_UP;
    if ( !str_cmp( arg, "d" ) || !str_cmp( arg, "down"  ) ) return DIR_DOWN;
    return MAX_DIR;
}



int get_exit_flag_number( char *arg )
{
    if ( !str_cmp( arg, "door" ) )              return EX_ISDOOR;
    if ( !str_cmp( arg, "closed" ) )            return EX_CLOSED;
    if ( !str_cmp( arg, "locked" ) )            return EX_LOCKED;
    if ( !str_cmp( arg, "bashed" ) )            return EX_BASHED;
    if ( !str_cmp( arg, "bashproof" ) )         return EX_BASHPROOF;
    if ( !str_cmp( arg, "pickproof" ) )         return EX_PICKPROOF;
    if ( !str_cmp( arg, "passproof" ) )         return EX_PASSPROOF;
    return EX_NONE;
}



char *get_exit_flag_string( int exit )
{
    static char buf[512];

    buf[0] = '\0';
    if ( exit & EX_ISDOOR    ) strcat( buf, " door"      );
    if ( exit & EX_CLOSED    ) strcat( buf, " closed"    );
    if ( exit & EX_LOCKED    ) strcat( buf, " locked"    );
    if ( exit & EX_BASHED    ) strcat( buf, " bashed"    );
    if ( exit & EX_BASHPROOF ) strcat( buf, " bashproof" );
    if ( exit & EX_PICKPROOF ) strcat( buf, " pickproof" );
    if ( exit & EX_PASSPROOF ) strcat( buf, " passproof" );
    return ( buf[0] != '\0' ) ? buf+1 : "open";
}



static EXIT_DATA *olc_exit( ROOM_INDEX_DATA *pRoom, int door )
{
    if ( pRoom->exit[door] == NULL )
        pRoom->exit[door] = new_exit();
    return pRoom->exit[door];
}

/* "<direction> <command> [argument]" in the room editor. */
static void redit_exit( CHAR_DATA *ch, ROOM_INDEX_DATA *pRoom, int door, char *argument )
{
    AREA_DATA *pArea = pRoom->area;
    ROOM_INDEX_DATA *pTarget;
    char cmd[MAX_INPUT_LENGTH];
    char buf[MAX_STRING_LENGTH];
    long value;
    int flag;

    argument = one_argument( argument, cmd );

    if ( !str_cmp( cmd, "delete" ) )
    {
        if ( pRoom->exit[door] == NULL )
        {
            send_to_char( "REdit:  Cannot delete a non-existant exit.\n\r", ch );
            return;
        }
        free_exit( pRoom->exit[door] );
        pRoom->exit[door] = NULL;
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Exit unlinked.\n\r", ch );
        return;
    }

    if ( !str_cmp( cmd, "link" ) || !str_cmp( cmd, "room" ) )
    {
        bool both = !str_cmp( cmd, "link" );

        if ( !olc_read_vnum( argument, &value ) )
        {
            snprintf( buf, sizeof(buf), "Syntax:  [direction] %s [vnum]\n\r", cmd );
            send_to_char( buf, ch );
            return;
        }
        if ( ( pTarget = get_room_index( value ) ) == NULL )
        {
            send_to_char( "REdit:  Cannot link to non-existant room.\n\r", ch );
            return;
        }
        if ( both )
        {
            /* The return exit lives in the other room and is saved with its area. */
            if ( !olc_check_builder( ch, pTarget->area, "REdit" ) )
                return;
            if ( pTarget->exit[rev_dir[door]] != NULL )
            {
                send_to_char( "REdit:  Remote side's exit already exists.\n\r", ch );
                return;
            }
        }
        olc_exit( pRoom, door )->to_room = pTarget;
        pRoom->exit[door]->vnum = value;
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        if ( both && !( pTarget == pRoom && rev_dir[door] == door ) )
        {
            EXIT_DATA *pBack = olc_exit( pTarget, rev_dir[door] );
            pBack->to_room = pRoom;
            pBack->vnum    = pRoom->vnum;
            SET_BIT( pTarget->area->area_flags, AREA_CHANGED );
        }
        send_to_char( both ? "Exit linked.\n\r" : "Exit set.\n\r", ch );
        return;
    }

    if ( !str_cmp( cmd, "dig" ) )
    {
        if ( !olc_read_vnum( argument, &value ) )
        {
            send_to_char( "Syntax:  [direction] dig <vnum>\n\r", ch );
            return;
        }
        if ( olc_create_room( ch, argument ) == NULL )
            return;
        send_to_char( "Room created.\n\r", ch );
        snprintf( buf, sizeof(buf), "link %li", value );
        redit_exit( ch, pRoom, door, buf );
        return;
    }

    if ( !str_cmp( cmd, "key" ) )
    {
        if ( !olc_read_vnum( argument, &value ) )
        {
            send_to_char( "Syntax:  [direction] key [vnum]\n\r", ch );
            return;
        }
        if ( get_obj_index( value ) == NULL )
        {
            send_to_char( "REdit:  Cannot use a non-existant object as a key.\n\r", ch );
            return;
        }
        olc_exit( pRoom, door )->key = value;
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Exit key set.\n\r", ch );
        return;
    }

    if ( !str_cmp( cmd, "name" ) )
    {
        if ( argument[0] == '\0' )
        {
            send_to_char( "Syntax:  [direction] name [string]\n\r", ch );
            return;
        }
        olc_set_string( &olc_exit( pRoom, door )->keyword, argument );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Exit name set.\n\r", ch );
        return;
    }

    if ( !str_cmp( cmd, "desc" ) || !str_cmp( cmd, "description" ) )
    {
        olc_edit_desc( ch, &olc_exit( pRoom, door )->description, argument, pArea );
        return;
    }

    if ( ( flag = get_exit_flag_number( cmd ) ) != EX_NONE )
    {
        EXIT_DATA *pExit = olc_exit( pRoom, door ), *pBack = NULL;
        const long state = EX_ISDOOR | EX_CLOSED | EX_LOCKED;

        TOGGLE_BIT( pExit->rs_flags,  flag );
        /* Only a door can be closed, only a closed door locked: locking
         * closes, closing makes a door, opening unlocks, no door opens. */
        if ( IS_SET( pExit->rs_flags, flag ) )
        {
            if ( flag & EX_LOCKED ) SET_BIT( pExit->rs_flags, EX_CLOSED );
            if ( flag & ( EX_CLOSED | EX_LOCKED ) ) SET_BIT( pExit->rs_flags, EX_ISDOOR );
        }
        else
        {
            if ( flag & EX_ISDOOR ) REMOVE_BIT( pExit->rs_flags, EX_CLOSED | EX_LOCKED );
            if ( flag & EX_CLOSED ) REMOVE_BIT( pExit->rs_flags, EX_LOCKED );
        }
        /* The live state follows: a reset copies rs_flags anyway. */
        pExit->exit_info = pExit->rs_flags;
        SET_BIT( pArea->area_flags, AREA_CHANGED );

        /* A door has two sides: match the other one when it links back and
         * the builder may edit it, or the door is shut from one side only. */
        if ( ( flag & state ) && pExit->to_room != NULL
          && ( pBack = pExit->to_room->exit[rev_dir[door]] ) != NULL
          && pBack->to_room == pRoom && IS_BUILDER( ch, pExit->to_room->area ) )
        {
            pBack->rs_flags = ( pBack->rs_flags & ~state ) | ( pExit->rs_flags & state );
            pBack->exit_info = pBack->rs_flags;
            SET_BIT( pExit->to_room->area->area_flags, AREA_CHANGED );
        }
        snprintf( buf, sizeof(buf), "Exit flags: %s.\n\r",
                  get_exit_flag_string( pExit->rs_flags ) );
        send_to_char( buf, ch );
        return;
    }

    send_to_char( "Syntax:  [direction] link|room|dig|key|name|desc|delete|<flag> ...\n\r", ch );
}

void redit( CHAR_DATA *ch, char *argument )
{
    AREA_DATA *pArea;
    ROOM_INDEX_DATA *pRoom;
    char arg[MAX_STRING_LENGTH];
    char arg1[MAX_STRING_LENGTH];
    char arg2[MAX_STRING_LENGTH];
    char buf[MAX_STRING_LENGTH];
    long value;
    int  door;

    if ( !olc_has_desc( ch ) || ch->in_room == NULL ) return;
    strcpy( arg, argument );
    smash_tilde( argument );
    argument = one_argument( argument, arg1 );
    strcpy( arg2, argument );

    /* The room editor edits the room you stand in, so check it every time:
     * walking into another area must not carry editing rights along. */
    pRoom = ch->in_room;
    pArea = pRoom->area;

    if ( !str_cmp( arg1, "show" ) || arg1[0] == '\0' )
    {
        snprintf( buf, sizeof(buf), "%li", pRoom->vnum );
        do_rshow( ch, buf );
        return;
    }

    if ( !str_cmp( arg1, "done" ) )
    {
        olc_finish( ch );
        return;
    }

    if ( !str_cmp( arg1, "?" ) )
    {
        do_help( ch, "redit" );
        return;
    }

    if ( !str_cmp( arg1, "create" ) )
    {
        if ( olc_create_room( ch, arg2 ) != NULL )
            send_to_char( "Room created.\n\r", ch );
        return;
    }

    /* Anything below changes this room; unknown words go to the interpreter. */
    door = get_direction_number( arg1 );
    if ( room_name_bit( arg1 ) != ROOM_NONE || sector_number( arg1 ) != SECT_MAX
      || ( door != MAX_DIR && arg2[0] != '\0' )
      || !str_cmp( arg1, "ed" ) || !str_cmp( arg1, "name" ) || !str_cmp( arg1, "desc" )
      || !str_cmp( arg1, "description" ) || !str_cmp( arg1, "format" ) || !str_cmp( arg1, "light" ) )
    {
        if ( pArea == NULL || !IS_BUILDER( ch, pArea ) )
        {
            send_to_char( "REdit:  You cannot build in this area.\n\r", ch );
            return;
        }
    }

    if ( room_name_bit( arg1 ) != ROOM_NONE )
    {
        TOGGLE_BIT( pRoom->room_flags, room_name_bit( arg1 ) );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Room flag toggled.\n\r", ch );
        return;
    }

    if ( sector_number( arg1 ) != SECT_MAX )
    {
        pRoom->sector_type = sector_number( arg1 );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Sector type set.\n\r", ch );
        return;
    }

    if ( door != MAX_DIR && arg2[0] != '\0' )
    {
        redit_exit( ch, pRoom, door, argument );
        return;
    }

    if ( !str_cmp( arg1, "ed" ) )
    {
        olc_edit_extra( ch, &pRoom->extra_descr, argument, pArea, "REdit" );
        return;
    }

    if ( !str_cmp( arg1, "name" ) )
    {
        if ( arg2[0] == '\0' )
        {
            send_to_char( "Syntax:  name [name]\n\r", ch );
            return;
        }
        olc_set_string( &pRoom->name, arg2 );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Name set.\n\r", ch );
        return;
    }

    if ( !str_cmp( arg1, "desc" ) || !str_cmp( arg1, "description" ) )
    {
        olc_edit_desc( ch, &pRoom->description, arg2, pArea );
        return;
    }

    if ( !str_cmp( arg1, "format" ) )
    {
        pRoom->description = format_string( pRoom->description );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "String formatted.\n\r", ch );
        return;
    }

    if ( !str_cmp( arg1, "light" ) )
    {
        if ( arg2[0] == '\0' || !is_number( arg2 ) )
        {
            send_to_char( "Syntax:  light [number]\n\r", ch );
            return;
        }
        value = atoi( arg2 );
        pRoom->light = value;
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Light set.\n\r", ch );
        return;
    }

    interpret( ch, arg );
    return;
}



/* A spell value that indexes skill_table, or NULL when it does not. */
static const char *olc_spell_name( long sn )
{
    if ( sn < 0 || sn >= MAX_SKILL || skill_table[sn].name == NULL )
        return NULL;
    return skill_table[sn].name;
}

static const char *olc_spell_label( long sn )
{
    const char *name = olc_spell_name( sn );
    return name != NULL ? name : sn == -1 ? "!NO SPELL!" : "!BAD SPELL!";
}

void show_obj_values( CHAR_DATA *ch, OBJ_INDEX_DATA *obj )
{
    char buf[MAX_STRING_LENGTH];
    OBJ_INDEX_DATA *pKey;

    switch( obj->item_type )
    {
    default:
        snprintf( buf, sizeof(buf), "v0: %li.  v1: %li.  v2: %li.  v3: %li.\n\r",
            obj->value[0], obj->value[1], obj->value[2], obj->value[3] );
        break;

    case ITEM_PORTAL:
        snprintf( buf, sizeof(buf), "Source Room(v3): %li\n\rDestination Room(v0): %li\n\r",
            obj->value[3], obj->value[0] );
        break;

    case ITEM_FOUNTAIN:
        snprintf( buf, sizeof(buf), "Liquid Type(v2): %s\n\r", get_type_liquid( obj->value[2] ) );
        break;

    case ITEM_LIGHT:
        if ( obj->value[2] == -1 )
            snprintf( buf, sizeof(buf), "Hours of light(v2): Infinite(-1)\n\r" );
        else
            snprintf( buf, sizeof(buf), "Hours of light(v2): %li\n\r", obj->value[2] );
        break;

    case ITEM_WAND:
    case ITEM_STAFF:
        snprintf( buf, sizeof(buf), "(v3) %s\n\rLevel (v0): %li\n\rCharges (v2)/(v1): %li / %li\n\r",
            olc_spell_label( obj->value[3] ), obj->value[0], obj->value[2], obj->value[1] );
        break;

    case ITEM_SCROLL:
    case ITEM_POTION:
    case ITEM_PILL:
        snprintf( buf, sizeof(buf), "(v1) %s\n\r(v2) %s\n\r(v3) %s\n\rLevel (v0): %li\n\r",
            olc_spell_label( obj->value[1] ), olc_spell_label( obj->value[2] ),
            olc_spell_label( obj->value[3] ), obj->value[0] );
        break;

    case ITEM_WEAPON:
        snprintf( buf, sizeof(buf), "Type(v3): %s\n\rMin dam(v1): %li\n\rMax dam(v2): %li\n\r",
            get_type_weapon( obj->value[3] ), obj->value[1], obj->value[2] );
        break;

    case ITEM_CONTAINER:
        pKey = get_obj_index( obj->value[2] );
        snprintf( buf, sizeof(buf), "Weight (v0): %li \n\rFlags (v1): %s\n\rKey (v2): %s (%li)\n\r",
            obj->value[0], get_flags_container( obj->value[1] ),
            pKey ? pKey->short_descr : "none", obj->value[2] );
        break;

    case ITEM_DRINK_CON:
        snprintf( buf, sizeof(buf), "Contains (v1)/(v0): %li/%li\n\rLiquid (v2): %s\n\rPoisoned? (v3): %s\n\r",
            obj->value[1], obj->value[0], get_type_liquid( obj->value[2] ),
            obj->value[3] != 0 ? "Yes" : "No" );
        break;

    case ITEM_FOOD:
        snprintf( buf, sizeof(buf), "Hours of food (v0): %li\n\rPoisoned? (v3): %s\n\r",
            obj->value[0], obj->value[3] != 0 ? "Yes" : "No" );
        break;

    case ITEM_MONEY:
        snprintf( buf, sizeof(buf), "Amount of Gold (v0): %li\n\r", obj->value[0] );
        break;
    }

    send_to_char( buf, ch );
    return;
}



void set_obj_values( CHAR_DATA *ch, OBJ_INDEX_DATA *pObj, int value_num, char *argument )
{
    bool set = FALSE;

    if ( value_num < 0 || value_num > 3 )
    {
        show_obj_values( ch, pObj );
        return;
    }

    switch( pObj->item_type )
    {
    case ITEM_FOUNTAIN:
    case ITEM_DRINK_CON:
        if ( value_num == 2 )
        {
            pObj->value[value_num] = get_liquid_type( argument );
            set = TRUE;
        }
        break;
    case ITEM_WAND: case ITEM_STAFF:
        if ( value_num == 3 )
        {
            pObj->value[value_num] = skill_lookup( argument );
            set = TRUE;
        }
        break;
    case ITEM_SCROLL: case ITEM_POTION: case ITEM_PILL:
        if ( value_num >= 1 )
        {
            pObj->value[value_num] = skill_lookup( argument );
            set = TRUE;
        }
        break;
    case ITEM_WEAPON:
        if ( value_num == 3 )
        {
            pObj->value[value_num] = get_weapon_type( argument );
            set = TRUE;
        }
        break;
    case ITEM_CONTAINER:
        if ( value_num == 1 )
        {
            pObj->value[value_num] = get_container_flags( argument );
            set = TRUE;
        }
        break;
    }
    if ( !set ) pObj->value[value_num] = atoi( argument );
    send_to_char( "Value set.\n\r", ch );
    show_obj_values( ch, pObj );
    return;
}



void oedit( CHAR_DATA *ch, char *argument )
{
    AREA_DATA *pArea;
    OBJ_INDEX_DATA *pObj;
    AFFECT_DATA *pAf;
    char arg[MAX_STRING_LENGTH];
    char arg1[MAX_STRING_LENGTH];
    char arg2[MAX_STRING_LENGTH];
    char buf[MAX_STRING_LENGTH];
    long value;

    if ( !olc_has_desc( ch ) ) return;
    pObj = (OBJ_INDEX_DATA *)ch->desc->pEdit;
    if ( pObj == NULL )
    {
        olc_finish( ch );
        return;
    }
    pArea = pObj->area;

    strcpy( arg, argument );
    smash_tilde( argument );
    argument = one_argument( argument, arg1 );
    strcpy( arg2, argument );

    if ( !str_cmp( arg1, "show" ) || arg1[0] == '\0' )
    {
        snprintf( buf, sizeof(buf), "%li", pObj->vnum );
        do_oshow( ch, buf );
        return;
    }

    if ( !str_cmp( arg1, "done" ) )
    {
        olc_finish( ch );
        return;
    }

    if ( !str_cmp( arg1, "?" ) )
    {
        do_help( ch, "oedit" );
        return;
    }

    if ( !str_cmp( arg1, "create" ) )
    {
        if ( ( pObj = olc_create_obj( ch, arg2 ) ) != NULL )
        {
            ch->desc->pEdit = (void *)pObj;
            send_to_char( "Object Created.\n\r", ch );
        }
        return;
    }

    if ( pArea == NULL || !IS_BUILDER( ch, pArea ) )
    {
        send_to_char( "OEdit:  You cannot build in this area.\n\r", ch );
        olc_finish( ch );
        return;
    }

    if ( !str_cmp( arg1, "addaffect" ) )
    {
        char mod[MAX_INPUT_LENGTH];

        argument = one_argument( argument, arg1 );
        one_argument( argument, mod );
        if ( arg1[0] == '\0' || mod[0] == '\0' || !is_number( mod ) )
        {
            send_to_char( "Syntax:  addaffect [location] [#mod]\n\r", ch );
            return;
        }
        if ( ( value = affect_name_loc( arg1 ) ) == APPLY_NONE && str_cmp( arg1, "none" ) )
        {
            send_to_char( "OEdit:  Unknown affect location.\n\r", ch );
            return;
        }

        pAf             =   new_affect();
        pAf->location   =   value;
        pAf->modifier   =   atoi( mod );
        pAf->type       =   -1;
        pAf->duration   =   -1;
        pAf->bitvector  =   0;
        pAf->next       =   pObj->affected;
        pObj->affected  =   pAf;

        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Affect added.\n\r", ch );
        return;
    }

    if ( !str_cmp( arg1, "delaffect" ) || !str_cmp( arg1, "remaffect" ) )
    {
        if ( ( pAf = pObj->affected ) == NULL )
        {
            send_to_char( "OEdit:  No affect to remove.\n\r", ch );
            return;
        }
        pObj->affected = pAf->next;
        free_affect( pAf );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Affect removed.\n\r", ch );
        return;
    }

    if ( ( value = item_name_type( arg1 ) ) != ITEM_NONE )
    {
        pObj->item_type = value;
        /* Old values mean something else for the new type. */
        pObj->value[0] = pObj->value[1] = pObj->value[2] = pObj->value[3] = 0;
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Type set.\n\r", ch );
        return;
    }

    if ( ( value = extra_name_bit( arg1 ) ) != EXTRA_NONE )
    {
        TOGGLE_BIT( pObj->extra_flags, value );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Extra flag toggled.\n\r", ch );
        return;
    }

    if ( ( value = wear_name_bit( arg1 ) ) != ITEM_WEAR_NONE )
    {
        TOGGLE_BIT( pObj->wear_flags, value );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Wear flag toggled.\n\r", ch );
        return;
    }

    if ( !str_cmp( arg1, "name" ) || !str_cmp( arg1, "short" ) || !str_cmp( arg1, "long" ) )
    {
        char **field = !str_cmp( arg1, "name" )  ? &pObj->name
                     : !str_cmp( arg1, "short" ) ? &pObj->short_descr : &pObj->description;

        if ( arg2[0] == '\0' )
        {
            snprintf( buf, sizeof(buf), "Syntax:  %.20s [string]\n\r", arg1 );
            send_to_char( buf, ch );
            return;
        }
        olc_set_string( field, arg2 );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( !str_cmp( arg1, "name" ) ? "Name set.\n\r"
                    : !str_cmp( arg1, "short" ) ? "Short description set.\n\r"
                    : "Long description set.\n\r", ch );
        return;
    }

    if ( ( ( arg1[0] == 'v' || arg1[0] == 'V' ) && arg1[1] >= '0' && arg1[1] <= '3' && arg1[2] == '\0' )
      || !str_cmp( arg1, "value0" ) || !str_cmp( arg1, "value1" )
      || !str_cmp( arg1, "value2" ) || !str_cmp( arg1, "value3" ) )
    {
        int number = arg1[strlen( arg1 ) - 1] - '0';

        if ( arg2[0] == '\0' )
        {
            snprintf( buf, sizeof(buf), "Syntax:  value%d [number]\n\ror       v%d [number]\n\r",
                      number, number );
            send_to_char( buf, ch );
            show_obj_values( ch, pObj );
            return;
        }
        set_obj_values( ch, pObj, number, arg2 );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        return;
    }

    if ( !str_cmp( arg1, "weight" ) || !str_cmp( arg1, "cost" ) )
    {
        if ( arg2[0] == '\0' || !is_number( arg2 ) )
        {
            snprintf( buf, sizeof(buf), "Syntax:  %.20s [number]\n\r", arg1 );
            send_to_char( buf, ch );
            return;
        }
        if ( !str_cmp( arg1, "weight" ) )
            pObj->weight = atoi( arg2 );
        else
            pObj->cost = atoi( arg2 );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( !str_cmp( arg1, "weight" ) ? "Weight set.\n\r" : "Cost set.\n\r", ch );
        return;
    }

    if ( !str_cmp( arg1, "ed" ) )
    {
        olc_edit_extra( ch, &pObj->extra_descr, argument, pArea, "OEdit" );
        return;
    }

    interpret( ch, arg );
    return;
}



int get_mob_sex_number( char* arg )
{
    if ( !str_cmp( arg, "neuter" ) )            return SEX_NEUTRAL;
    if ( !str_cmp( arg, "male" ) )              return SEX_MALE;
    if ( !str_cmp( arg, "female" ) )            return SEX_FEMALE;
    return SEX_NONE;
}



SPEC_FUN *get_mob_spec( char* arg )
{
    char buf[MAX_STRING_LENGTH];

    snprintf( buf, sizeof(buf), "spec_%s", arg );
    return spec_lookup( buf );
}



static SHOP_DATA *medit_shop( MOB_INDEX_DATA *pMob )
{
    /* The boot-time shop list is only used while loading; OLC shops hang off
     * the mobile alone, so deleting one can never leave a stale list link. */
    if ( pMob->pShop == NULL )
    {
        pMob->pShop         = new_shop();
        pMob->pShop->keeper = pMob->vnum;
    }
    return pMob->pShop;
}

static void medit_shop_syntax( CHAR_DATA *ch )
{
    char buf[MAX_INPUT_LENGTH];

    send_to_char( "Syntax:  shop hours [#opening 0-23] [#closing 0-23]\n\r", ch );
    send_to_char( "         shop profit [#buying%] [#selling%]\n\r", ch );
    snprintf( buf, sizeof(buf), "         shop type [#0-%d] [item type|none]\n\r", MAX_TRADE - 1 );
    send_to_char( buf, ch );
    send_to_char( "         shop delete\n\r", ch );
}

static void medit_shop_command( CHAR_DATA *ch, MOB_INDEX_DATA *pMob, char *argument )
{
    AREA_DATA *pArea = pMob->area;
    char cmd[MAX_INPUT_LENGTH], first[MAX_INPUT_LENGTH], second[MAX_INPUT_LENGTH];

    argument = one_argument( argument, cmd );
    argument = one_argument( argument, first );
    one_argument( argument, second );

    if ( !str_cmp( cmd, "hours" ) )
    {
        long open, close;
        if ( !is_number( first ) || !is_number( second )
          || ( open = atoi( first ) ) < 0 || open > 23
          || ( close = atoi( second ) ) < 0 || close > 23 )
        {
            medit_shop_syntax( ch );
            return;
        }
        medit_shop( pMob )->open_hour  = open;
        pMob->pShop->close_hour        = close;
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Shop hours set.\n\r", ch );
        return;
    }

    if ( !str_cmp( cmd, "profit" ) )
    {
        long buy, sell;
        if ( !is_number( first ) || !is_number( second )
          || ( buy = atoi( first ) ) <= 0 || ( sell = atoi( second ) ) <= 0 )
        {
            medit_shop_syntax( ch );
            return;
        }
        medit_shop( pMob )->profit_buy = buy;
        pMob->pShop->profit_sell       = sell;
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Shop profit set.\n\r", ch );
        return;
    }

    if ( !str_cmp( cmd, "type" ) )
    {
        long slot, type;
        if ( !is_number( first ) || second[0] == '\0'
          || ( slot = atoi( first ) ) < 0 || slot >= MAX_TRADE )
        {
            medit_shop_syntax( ch );
            return;
        }
        if ( !str_cmp( second, "none" ) )
            type = ITEM_NONE;
        else if ( ( type = item_name_type( second ) ) == ITEM_NONE )
        {
            send_to_char( "MEdit:  That type of item is not known.\n\r", ch );
            return;
        }
        medit_shop( pMob )->buy_type[slot] = type;
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Shop type set.\n\r", ch );
        return;
    }

    if ( !str_cmp( cmd, "delete" ) )
    {
        if ( pMob->pShop == NULL )
        {
            send_to_char( "MEdit:  Cannot delete a shop that is non-existant.\n\r", ch );
            return;
        }
        free_shop( pMob->pShop );
        pMob->pShop = NULL;
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Shop deleted.\n\r", ch );
        return;
    }

    medit_shop_syntax( ch );
}

void medit( CHAR_DATA *ch, char *argument )
{
    AREA_DATA *pArea;
    MOB_INDEX_DATA *pMob;
    char arg[MAX_STRING_LENGTH];
    char arg1[MAX_STRING_LENGTH];
    char arg2[MAX_STRING_LENGTH];
    char buf[MAX_STRING_LENGTH];
    long value;
    SPEC_FUN *spec;

    if ( !olc_has_desc( ch ) ) return;
    pMob = (MOB_INDEX_DATA *)ch->desc->pEdit;
    if ( pMob == NULL )
    {
        olc_finish( ch );
        return;
    }
    pArea = pMob->area;

    strcpy( arg, argument );
    smash_tilde( argument );
    argument = one_argument( argument, arg1 );
    strcpy( arg2, argument );

    if ( !str_cmp( arg1, "show" ) || arg1[0] == '\0' )
    {
        snprintf( buf, sizeof(buf), "%li", pMob->vnum );
        do_mshow( ch, buf );
        return;
    }

    if ( !str_cmp( arg1, "done" ) )
    {
        olc_finish( ch );
        return;
    }

    if ( !str_cmp( arg1, "?" ) )
    {
        do_help( ch, "medit" );
        return;
    }

    if ( !str_cmp( arg1, "create" ) )
    {
        if ( ( pMob = olc_create_mob( ch, arg2 ) ) != NULL )
        {
            ch->desc->pEdit = (void *)pMob;
            send_to_char( "Mobile Created.\n\r", ch );
        }
        return;
    }

    if ( pArea == NULL || !IS_BUILDER( ch, pArea ) )
    {
        send_to_char( "MEdit:  You cannot build in this area.\n\r", ch );
        olc_finish( ch );
        return;
    }

    if ( !str_cmp( arg1, "shop" ) )
    {
        medit_shop_command( ch, pMob, argument );
        return;
    }

    if ( !str_cmp( arg1, "name" ) || !str_cmp( arg1, "short" ) || !str_cmp( arg1, "long" ) )
    {
        if ( arg2[0] == '\0' )
        {
            snprintf( buf, sizeof(buf), "Syntax:  %.20s [string]\n\r", arg1 );
            send_to_char( buf, ch );
            return;
        }
        if ( !str_cmp( arg1, "name" ) )
            olc_set_string( &pMob->player_name, arg2 );
        else if ( !str_cmp( arg1, "short" ) )
            olc_set_string( &pMob->short_descr, arg2 );
        else
        {
            /* The room line ends in a newline when shown. */
            snprintf( buf, sizeof(buf), "%.4000s\n\r", arg2 );
            olc_set_string( &pMob->long_descr, buf );
        }
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( !str_cmp( arg1, "name" ) ? "Name set.\n\r"
                    : !str_cmp( arg1, "short" ) ? "Short description set.\n\r"
                    : "Long description set.\n\r", ch );
        return;
    }

    if ( !str_cmp( arg1, "desc" ) || !str_cmp( arg1, "description" ) )
    {
        olc_edit_desc( ch, &pMob->description, arg2, pArea );
        return;
    }

    if ( get_mob_sex_number( arg1 ) != SEX_NONE )
    {
        pMob->sex = get_mob_sex_number( arg1 );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Sex set.\n\r", ch );
        return;
    }

    if ( !str_cmp( arg1, "level" ) )
    {
        if ( arg2[0] == '\0' || !is_number( arg2 ) || atoi( arg2 ) < 0 )
        {
            send_to_char( "Syntax:  level [number]\n\r", ch );
            return;
        }
        pMob->level = atoi( arg2 );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Level set.\n\r", ch );
        return;
    }

    if ( ( value = act_name_bit( arg1 ) ) != ACT_NONE )
    {
        pMob->act ^= value;
        SET_BIT( pMob->act, ACT_IS_NPC );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Act flag toggled.\n\r", ch );
        return;
    }

    if ( ( value = affect_name_bit( arg1 ) ) != AFFECT_NONE )
    {
        pMob->affected_by ^= value;
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Affect flag toggled.\n\r", ch );
        return;
    }

    if ( arg2[0] == '\0' && ( spec = get_mob_spec( arg1 ) ) != NULL )
    {
        pMob->spec_fun = spec;
        snprintf( buf, sizeof(buf), "spec_%.200s", arg1 );
        free_string( pMob->spec_name );
        pMob->spec_name = str_dup( buf );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Spec set.\n\r", ch );
        return;
    }

    if ( !str_cmp( arg, "none" ) )
    {
        pMob->spec_fun = NULL;
        free_string( pMob->spec_name );
        pMob->spec_name = str_dup( "" );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Spec removed.\n\r", ch );
        return;
    }

    interpret( ch, arg );
    return;
}



void do_aedit( CHAR_DATA *ch, char *argument )
{
    AREA_DATA *pArea;

    if ( !olc_has_desc( ch ) || ch->in_room == NULL ) return;
    pArea = ch->in_room->area;

    if ( is_number( argument ) )
    {
        if ( ( pArea = get_area_data( atoi( argument ) ) ) == NULL )
        {
            send_to_char( "That area vnum does not exist.\n\r", ch );
            return;
        }
    }
    else if ( !str_cmp( argument, "reset" ) )
    {
        if ( !olc_check_builder( ch, pArea, "AEdit" ) )
            return;
        reset_area( pArea );
        send_to_char( "Area reset.\n\r", ch );
        return;
    }
    else if ( !str_cmp( argument, "create" ) )
    {
        pArea = olc_create_area();
        send_to_char( "Area Created.\n\r", ch );
    }

    if ( !olc_check_builder( ch, pArea, "AEdit" ) )
        return;
    ch->desc->pEdit = (void *)pArea;
    ch->desc->connected = CON_AEDITOR;
    return;
}



void do_oedit( CHAR_DATA *ch, char *argument )
{
    OBJ_INDEX_DATA *pObj;
    char arg1[MAX_STRING_LENGTH];

    if ( !olc_has_desc( ch ) ) return;
    argument = one_argument( argument, arg1 );

    if ( is_number( arg1 ) )
    {
        if ( ( pObj = get_obj_index( atoi( arg1 ) ) ) == NULL )
        {
            send_to_char( "OEdit:  That vnum does not exist.\n\r", ch );
            return;
        }
        if ( !olc_check_builder( ch, pObj->area, "OEdit" ) )
            return;
    }
    else if ( !str_cmp( arg1, "create" ) )
    {
        if ( ( pObj = olc_create_obj( ch, argument ) ) == NULL )
            return;
        send_to_char( "Object Created.\n\r", ch );
    }
    else
    {
        send_to_char( "OEdit:  There is no default object to edit.\n\r", ch );
        return;
    }

    ch->desc->pEdit = (void *)pObj;
    ch->desc->connected = CON_OEDITOR;
    return;
}



void do_redit( CHAR_DATA *ch, char *argument )
{
    ROOM_INDEX_DATA *pRoom;
    char arg1[MAX_STRING_LENGTH];

    if ( !olc_has_desc( ch ) || ch->in_room == NULL ) return;
    argument = one_argument( argument, arg1 );
    pRoom = ch->in_room;

    if ( is_number( arg1 ) )
    {
        if ( ( pRoom = get_room_index( atoi( arg1 ) ) ) == NULL )
        {
            send_to_char( "REdit:  That vnum does not exist.\n\r", ch );
            return;
        }
    }
    else if ( !str_cmp( arg1, "create" ) )
    {
        if ( ( pRoom = olc_create_room( ch, argument ) ) == NULL )
            return;
        send_to_char( "Room created.\n\r", ch );
    }

    if ( !olc_check_builder( ch, pRoom->area, "REdit" ) )
        return;

    /* The room editor works on the room you stand in, so go there. */
    if ( pRoom != ch->in_room )
    {
        char_from_room( ch );
        char_to_room( ch, pRoom );
    }
    ch->desc->pEdit = NULL;
    ch->desc->connected = CON_REDITOR;
    return;
}



void do_medit( CHAR_DATA *ch, char *argument )
{
    MOB_INDEX_DATA *pMob;
    char arg1[MAX_STRING_LENGTH];

    if ( !olc_has_desc( ch ) ) return;
    argument = one_argument( argument, arg1 );

    if ( is_number( arg1 ) )
    {
        if ( ( pMob = get_mob_index( atoi( arg1 ) ) ) == NULL )
        {
            send_to_char( "MEdit:  That vnum does not exist.\n\r", ch );
            return;
        }
        if ( !olc_check_builder( ch, pMob->area, "MEdit" ) )
            return;
    }
    else if ( !str_cmp( arg1, "create" ) )
    {
        if ( ( pMob = olc_create_mob( ch, argument ) ) == NULL )
            return;
        send_to_char( "Mobile Created.\n\r", ch );
    }
    else
    {
        send_to_char( "MEdit:  There is no default mobile to edit.\n\r", ch );
        return;
    }

    ch->desc->pEdit = (void *)pMob;
    ch->desc->connected = CON_MEDITOR;
    return;
}



void do_ashow( CHAR_DATA *ch, char *argument )
{
    char arg1 [MAX_INPUT_LENGTH];
    char buf  [MAX_STRING_LENGTH];
    AREA_DATA *pArea;

    smash_tilde( argument );
    strcpy( arg1, argument );

    if ( is_number( arg1 ) )
        pArea = get_area_data( atoi( arg1 ) );
    else
        pArea = ch->in_room->area;
        
    if (!pArea)
      pArea = ch->in_room->area;

    sprintf( buf, "Name: '%s'\n\r", pArea->name );
    send_to_char( buf, ch );

    sprintf( buf, "File: '%s'\n\r", pArea->filename );
    send_to_char( buf, ch );

    sprintf( buf, "Age: %li; Players: %li\n\r", pArea->age, pArea->nplayer );
    send_to_char( buf, ch );

    sprintf( buf, "Builders '%s'\n\r", pArea->builders );
    send_to_char( buf, ch );

    sprintf( buf, "Vnums: %li-%li\n\r", pArea->lvnum, pArea->uvnum );
    send_to_char( buf, ch );

    sprintf( buf, "Flags: %s\n\r", area_bit_name( pArea->area_flags ) );
    send_to_char( buf, ch );

    return;
}



void do_rshow( CHAR_DATA *ch, char *argument )
{
    OBJ_DATA        *obj;
    CHAR_DATA       *rch;
    ROOM_INDEX_DATA *location;
    EXTRA_DESCR_DATA *ed;
    char             buf  [ MAX_STRING_LENGTH ];
    char             arg  [ MAX_INPUT_LENGTH  ];
    int              door;

    one_argument( argument, arg );
    location = ( arg[0] == '\0' ) ? ch->in_room : find_location( ch, arg );
    if ( !location )
    {
        send_to_char( "No such location.\n\r", ch );
        return;
    }

    if ( ch->in_room != location && room_is_private( location ) )
    {
        send_to_char( "That room is private right now.\n\r", ch );
        return;
    }

    /* Sent piece by piece: a long description plus a crowded room used to
     * overflow one fixed buffer. */
    snprintf( buf, sizeof(buf), "Name: '%s'\n\rArea: [%3li] '%s'\n\r",
        location->name,
        location->area ? location->area->vnum : -1,
        location->area ? location->area->name : "No Area" );
    send_to_char( buf, ch );

    snprintf( buf, sizeof(buf), "Vnum: %li\n\rSector: %s\n\rLight: %li\n\rRoom flags: %s\n\rDescription:\n\r",
        location->vnum, sector_name( location->sector_type ), location->light,
        room_bit_name( location->room_flags ) );
    send_to_char( buf, ch );
    send_to_char( location->description, ch );

    if ( location->extra_descr )
    {
        send_to_char( "Extra description keywords: '", ch );
        for ( ed = location->extra_descr; ed; ed = ed->next )
        {
            send_to_char( ed->keyword, ch );
            if ( ed->next )
                send_to_char( " ", ch );
        }
        send_to_char( "'\n\r", ch );
    }

    send_to_char( "Characters:", ch );
    for ( rch = location->people; rch; rch = rch->next_in_room )
    {
        if ( !can_see( ch, rch ) )
            continue;
        send_to_char( " ", ch );
        one_argument( rch->name, buf );
        send_to_char( buf, ch );
    }

    send_to_char( "\n\rObjects:   ", ch );
    for ( obj = location->contents; obj; obj = obj->next_content )
    {
        send_to_char( " ", ch );
        one_argument( STR(obj, name), buf );
        send_to_char( buf, ch );
    }
    send_to_char( "\n\r", ch );

    for ( door = 0; door < MAX_DIR; door++ )
    {
        EXIT_DATA *pexit;

        if ( ( pexit = location->exit[door] ) )
        {
            snprintf( buf, sizeof(buf),
                "Door: %5s.  To: %li.  Key: %li.  Exit flags: %s '%s'.\n\r",
                dir_name[door],
                pexit->to_room ? pexit->to_room->vnum : 0,
                pexit->key,
                get_exit_flag_string( pexit->rs_flags ),
                ( pexit->keyword != NULL ) ? pexit->keyword : "" );
            send_to_char( buf, ch );
            if ( pexit->description != NULL && pexit->description[0] != '\0' )
                send_to_char( pexit->description, ch );
        }
    }
    return;
}



void do_mshow( CHAR_DATA *ch, char *argument )
{
    char buf[MAX_STRING_LENGTH];
    char arg[MAX_INPUT_LENGTH];
    MOB_INDEX_DATA *victim;

    one_argument( argument, arg );

    if ( arg[0] == '\0' )
    {
        send_to_char( "MShow whom?\n\r", ch );
        return;
    }

    if ( ( victim = get_mob_index( atoi( arg ) ) ) == NULL )
    {
        send_to_char( "Invalid mob index VNUM.\n\r", ch );
        return;
    }

    snprintf( buf, sizeof(buf), "Name: '%s'\n\rArea %li: '%s'\n\r",
        victim->player_name,
        victim->area == NULL ? -1        : victim->area->vnum,
        victim->area == NULL ? "No Area" : victim->area->name );
    send_to_char( buf, ch );

    snprintf( buf, sizeof(buf), "Act: %s\n\r", act_bit_name( victim->act ) );
    send_to_char( buf, ch );

    snprintf( buf, sizeof(buf), "Vnum: %li\n\rSex:  %s\n\rLevel: %li\n\r",
        victim->vnum,
        victim->sex == SEX_MALE    ? "male"   :
        victim->sex == SEX_FEMALE  ? "female" : "neutral",
        victim->level );
    send_to_char( buf, ch );

    snprintf( buf, sizeof(buf), "Affected by: %s\n\r", affect_bit_name( victim->affected_by ) );
    send_to_char( buf, ch );

    snprintf( buf, sizeof(buf), "Short description: %s\n\rLong description:\n\r",
        victim->short_descr );
    send_to_char( buf, ch );
    send_to_char( victim->long_descr, ch );
    /* The description was formatted but never sent before. */
    send_to_char( "Description:\n\r", ch );
    send_to_char( victim->description, ch );

    if ( victim->spec_fun != NULL )
    {
        snprintf( buf, sizeof(buf), "Spec fun: %s\n\r",
                  victim->spec_name ? victim->spec_name : "(unnamed)" );
        send_to_char( buf, ch );
    }

    if ( victim->pShop != NULL )
    {
        SHOP_DATA *pShop = victim->pShop;
        int iTrade;

        snprintf( buf, sizeof(buf), "Shop data (for %li):\n\r    Will buy at %li%%, and sell at %li%%.\n\r",
            pShop->keeper, pShop->profit_buy, pShop->profit_sell );
        send_to_char( buf, ch );
        snprintf( buf, sizeof(buf), "    Opens at %li, closes at %li.\n\r",
            pShop->open_hour, pShop->close_hour );
        send_to_char( buf, ch );

        for ( iTrade = 0; iTrade < MAX_TRADE; iTrade++ )
        {
            if ( pShop->buy_type[iTrade] != ITEM_NONE )
            {
                snprintf( buf, sizeof(buf), "    Buys %ss (slot %d)\n\r",
                    item_type_name( pShop->buy_type[iTrade] ), iTrade );
                send_to_char( buf, ch );
            }
        }
    }

    return;
}



void do_oshow( CHAR_DATA *ch, char *argument )
{
    char buf[MAX_STRING_LENGTH];
    char arg[MAX_INPUT_LENGTH];
    AFFECT_DATA *paf;
    OBJ_INDEX_DATA *obj;

    one_argument( argument, arg );

    if ( arg[0] == '\0' )
    {
    send_to_char( "OShow what?\n\r", ch );
        return;
    }

    if ( ( obj = get_obj_index( atoi( arg ) ) ) == NULL )
    {
    send_to_char( "Invalid VNUM reference.\n\r", ch );
        return;
    }

    sprintf( buf, "Name: '%s'\n\rArea %li: '%s'\n\r",
    obj->name,
    obj->area == NULL ? -1        : obj->area->vnum,
    obj->area == NULL ? "No Area" : obj->area->name );
    send_to_char( buf, ch );


    sprintf( buf, "Vnum: %li\n\rType: %s\n\r",
    obj->vnum,
    item_type_name( obj->item_type ) );
    send_to_char( buf, ch );

    sprintf( buf, "Short description: %s\n\rLong description: %s\n\r",
        obj->short_descr, obj->description );
    send_to_char( buf, ch );

    sprintf( buf, "Wear flags: %s\n\rExtra flags: %s\n\r",
    wear_bit_name( obj->wear_flags ),
    extra_bit_name( obj->extra_flags ) );
    send_to_char( buf, ch );

    sprintf( buf, "Weight: %li\n\rCost: %li\n\r",
    obj->weight, obj->cost );
    send_to_char( buf, ch );

    show_obj_values( ch, obj );

    if ( obj->extra_descr != NULL )
    {
        EXTRA_DESCR_DATA *ed;

    send_to_char( "Extra description keywords: ", ch );

        for ( ed = obj->extra_descr; ed != NULL; ed = ed->next )
        {
        send_to_char( "'", ch );
            send_to_char( ed->keyword, ch );
        send_to_char( "'", ch );
        }

    send_to_char( "\n\r", ch );
    }

    for ( paf = obj->affected; paf != NULL; paf = paf->next )
    {
       sprintf( buf, "Affects %s by %li.\n\r", affect_loc_name( paf->location ),
                                              paf->modifier );
       send_to_char( buf, ch );
    }

    return;
}



static void display_resets( CHAR_DATA *ch )
{
    char buf[MAX_STRING_LENGTH];
    char line[MAX_STRING_LENGTH + 16];
    AREA_DATA  *pArea = ch->in_room->area;
    RESET_DATA *pReset;
    MOB_INDEX_DATA *pMob = NULL;
    int iReset = 0;

    for ( pReset = pArea->reset_first; pReset; pReset = pReset->next )
    {
        MOB_INDEX_DATA  *pMobIndex;
        OBJ_INDEX_DATA  *pObj;
        OBJ_INDEX_DATA  *pObjTo;
        ROOM_INDEX_DATA *pRoomIndex;

        ++iReset;

        /* Every line is shown, including broken ones: those are the ones a
         * builder needs to see (they used to be skipped silently). */
        switch ( pReset->command )
        {
        default:
            snprintf( buf, sizeof(buf), "Bad reset command: %c.\n\r", pReset->command );
            break;

        case 'M':
            pMob = NULL;
            if ( !( pMobIndex = get_mob_index( pReset->arg1 ) ) )
                snprintf( buf, sizeof(buf), "Load Mobile - Bad Mob %li\n\r", pReset->arg1 );
            else if ( !( pRoomIndex = get_room_index( pReset->arg3 ) ) )
                snprintf( buf, sizeof(buf), "Load Mobile - Bad Room %li\n\r", pReset->arg3 );
            else
            {
                pMob = pMobIndex;
                snprintf( buf, sizeof(buf), "Loads %s (%li) in %s (%li) (max %li)\n\r",
                    pMob->short_descr, pReset->arg1, pRoomIndex->name,
                    pReset->arg3, pReset->arg2 );
            }
            break;

        case 'O':
            if ( !( pObj = get_obj_index( pReset->arg1 ) ) )
                snprintf( buf, sizeof(buf), "Load Object - Bad Object %li\n\r", pReset->arg1 );
            else if ( !( pRoomIndex = get_room_index( pReset->arg3 ) ) )
                snprintf( buf, sizeof(buf), "Load Object - Bad Room %li\n\r", pReset->arg3 );
            else
                snprintf( buf, sizeof(buf), "   Loads %s (%li) in %s (%li)\n\r",
                    pObj->short_descr, pReset->arg1, pRoomIndex->name, pReset->arg3 );
            break;

        case 'P':
            if ( !( pObj = get_obj_index( pReset->arg1 ) ) )
                snprintf( buf, sizeof(buf), "Put Object - Bad Object %li\n\r", pReset->arg1 );
            else if ( !( pObjTo = get_obj_index( pReset->arg3 ) ) )
                snprintf( buf, sizeof(buf), "Put Object - Bad To Object %li\n\r", pReset->arg3 );
            else
                snprintf( buf, sizeof(buf), "   Loads %s (%li) inside %s (%li)\n\r",
                    pObj->short_descr, pReset->arg1, pObjTo->short_descr, pReset->arg3 );
            break;

        case 'G':
        case 'E':
            if ( !( pObj = get_obj_index( pReset->arg1 ) ) )
                snprintf( buf, sizeof(buf), "Give/Equip Object - Bad Object %li\n\r", pReset->arg1 );
            else if ( !pMob )
                snprintf( buf, sizeof(buf), "Give/Equip Object - No Previous Mobile\n\r" );
            else if ( pMob->pShop )
                snprintf( buf, sizeof(buf), "   Loads %s (%li) in the inventory of %s (%li) shopkeeper\n\r",
                    pObj->short_descr, pReset->arg1, pMob->short_descr, pMob->vnum );
            else
                snprintf( buf, sizeof(buf), "   Loads %s (%li) %s of %s (%li)\n\r",
                    pObj->short_descr, pReset->arg1,
                    ( pReset->command == 'G' ) ? wear_loc_name( WEAR_NONE )
                                               : wear_loc_name( pReset->arg3 ),
                    pMob->short_descr, pMob->vnum );
            break;

        case 'R':
            if ( !( pRoomIndex = get_room_index( pReset->arg1 ) ) )
                snprintf( buf, sizeof(buf), "Randomize Exits - Bad Room %li\n\r", pReset->arg1 );
            else
                snprintf( buf, sizeof(buf), "Exits are randomized in %s (%li)\n\r",
                    pRoomIndex->name, pReset->arg1 );
            break;
        }
        snprintf( line, sizeof(line), "%2d- %s", iReset, buf );
        send_to_char( line, ch );
    }

    return;
}



/* Insert so the reset becomes number 'index' (1-based); 0 or past the end appends. */
static void add_reset( AREA_DATA *area, RESET_DATA *pReset, int index )
{
    RESET_DATA *reset;
    int iReset;

    pReset->next = NULL;
    if ( area->reset_first == NULL )
    {
        area->reset_first = area->reset_last = pReset;
        return;
    }

    if ( index == 1 )
    {
        pReset->next = area->reset_first;
        area->reset_first = pReset;
        return;
    }

    if ( index <= 0 )
    {
        area->reset_last->next = pReset;
        area->reset_last = pReset;
        return;
    }

    for ( reset = area->reset_first, iReset = 2; reset->next != NULL && iReset < index;
          reset = reset->next, iReset++ )
        ;
    pReset->next = reset->next;
    reset->next  = pReset;
    if ( pReset->next == NULL ) area->reset_last = pReset;
    return;
}



static void resets_syntax( CHAR_DATA *ch )
{
    send_to_char( "Syntax: RESET <number> OBJ <vnum> <wear location|inv>\n\r", ch );
    send_to_char( "        RESET <number> OBJ <vnum> INside <container vnum>\n\r", ch );
    send_to_char( "        RESET <number> OBJ <vnum> room\n\r", ch );
    send_to_char( "        RESET <number> MOB <vnum> [<max #>]\n\r", ch );
    send_to_char( "        RESET <number> DELETE\n\r", ch );
}

void do_resets( CHAR_DATA *ch, char *argument )
{
    char arg1[MAX_INPUT_LENGTH];
    char arg2[MAX_INPUT_LENGTH];
    char arg3[MAX_INPUT_LENGTH];
    char arg4[MAX_INPUT_LENGTH];
    char arg5[MAX_INPUT_LENGTH];
    AREA_DATA *pArea;
    RESET_DATA *pReset;
    long vnum;

    if ( ch->in_room == NULL || ( pArea = ch->in_room->area ) == NULL )
        return;

    argument = one_argument( argument, arg1 );
    argument = one_argument( argument, arg2 );
    argument = one_argument( argument, arg3 );
    argument = one_argument( argument, arg4 );
    argument = one_argument( argument, arg5 );

    if ( arg1[0] == '\0' )
    {
        if ( pArea->reset_first != NULL )
        {
            send_to_char( "Resets:\n\r", ch );
            display_resets( ch );
        }
        else
            send_to_char( "No resets in this area.\n\r", ch );
        return;
    }

    if ( !is_number( arg1 ) )
    {
        resets_syntax( ch );
        return;
    }

    if ( !olc_check_builder( ch, pArea, "Resets" ) )
        return;

    if ( !str_cmp( arg2, "delete" ) )
    {
        int target = atoi( arg1 ), iReset = 1;
        RESET_DATA *prev = NULL;

        for ( pReset = pArea->reset_first; pReset != NULL && iReset < target;
              prev = pReset, pReset = pReset->next, iReset++ )
            ;
        if ( pReset == NULL || target < 1 )
        {
            send_to_char( "Reset not found.\n\r", ch );
            return;
        }
        if ( prev == NULL )
            pArea->reset_first = pReset->next;
        else
            prev->next = pReset->next;
        if ( pArea->reset_last == pReset )
            pArea->reset_last = prev;
        free_reset_data( pReset );
        SET_BIT( pArea->area_flags, AREA_CHANGED );
        send_to_char( "Reset deleted.\n\r", ch );
        return;
    }

    if ( ( str_cmp( arg2, "mob" ) && str_cmp( arg2, "obj" ) ) || !olc_read_vnum( arg3, &vnum ) )
    {
        resets_syntax( ch );
        return;
    }

    if ( !str_cmp( arg2, "mob" ) )
    {
        if ( get_mob_index( vnum ) == NULL )
        {
            send_to_char( "Resets:  No mobile has that vnum.\n\r", ch );
            return;
        }
        pReset          = new_reset_data();
        pReset->command = 'M';
        pReset->arg1    = vnum;
        pReset->arg2    = is_number( arg4 ) && atoi( arg4 ) > 0 ? atoi( arg4 ) : 5; /* Max # */
        pReset->arg3    = ch->in_room->vnum;
    }
    else
    {
        if ( get_obj_index( vnum ) == NULL )
        {
            send_to_char( "Resets:  No object has that vnum.\n\r", ch );
            return;
        }
        if ( !str_cmp( arg4, "inside" ) || !str_cmp( arg4, "in" ) )
        {
            long container;
            if ( !olc_read_vnum( arg5, &container ) || get_obj_index( container ) == NULL )
            {
                send_to_char( "Resets:  Give the vnum of an existing container.\n\r", ch );
                return;
            }
            pReset          = new_reset_data();
            pReset->command = 'P';
            pReset->arg3    = container;
        }
        else if ( !str_cmp( arg4, "room" ) )
        {
            pReset          = new_reset_data();
            pReset->command = 'O';
            pReset->arg3    = ch->in_room->vnum;
        }
        else
        {
            long wear = !str_cmp( arg4, "inv" ) ? WEAR_NONE : wear_name_loc( arg4 );
            pReset          = new_reset_data();
            pReset->command = wear == WEAR_NONE ? 'G' : 'E';
            pReset->arg3    = wear == WEAR_NONE ? 0 : wear;
        }
        pReset->arg1 = vnum;
        pReset->arg2 = 0;
    }

    add_reset( pArea, pReset, atoi( arg1 ) );
    SET_BIT( pArea->area_flags, AREA_CHANGED );
    send_to_char( "Reset added.\n\r", ch );
    return;
}



static void report_area_save(const char *file, enum atomic_save_result result,
                             const struct atomic_save_error *error)
{
    char buf[MAX_STRING_LENGTH];
    if (result == ATOMIC_SAVE_OK) return;
    snprintf(buf, sizeof(buf), "Area save %s for %s at %s (errno %d, cleanup %d)",
	result == ATOMIC_SAVE_FAILED ? "FAILED" : "durability uncertain",
	file, error->stage ? error->stage : "unknown", error->number,
	error->cleanup_number);
    log_string(buf);
}

/*
 * Saving renders the file in memory first. A file whose bytes are already on
 * disk is left alone: "asave world" after editing one area rewrites (and
 * syncs) one file, not every area. Changed files go out in one write.
 *
 * Rendering uses a small append buffer with its own number formatting:
 * stdio's fprintf was about two thirds of the cost of a world save.
 */
typedef struct
{
    char  *data;
    size_t size, capacity;
    bool   failed;
} SAVE_BLOB;

typedef void SAVE_RENDERER( SAVE_BLOB *ob, void *context );

static void ob_put( SAVE_BLOB *ob, const char *text, size_t n )
{
    if ( ob->failed || n == 0 )
        return;
    if ( ob->size + n + 1 > ob->capacity )
    {
        size_t grown = ob->capacity ? ob->capacity : 16384;
        char *bigger;
        while ( grown < ob->size + n + 1 )
            grown *= 2;
        if ( ( bigger = realloc( ob->data, grown ) ) == NULL )
        {
            ob->failed = TRUE;
            return;
        }
        ob->data = bigger;
        ob->capacity = grown;
    }
    memcpy( ob->data + ob->size, text, n );
    ob->size += n;
    ob->data[ob->size] = '\0';
}

static void ob_puts( SAVE_BLOB *ob, const char *text )
{
    ob_put( ob, text, strlen( text ) );
}

static void ob_long( SAVE_BLOB *ob, long value )
{
    char digits[24], *end = digits + sizeof(digits), *p = end;
    unsigned long magnitude = value < 0 ? 0UL - (unsigned long)value : (unsigned long)value;

    do { *--p = (char)( '0' + magnitude % 10 ); magnitude /= 10; } while ( magnitude );
    if ( value < 0 )
        *--p = '-';
    ob_put( ob, p, (size_t)( end - p ) );
}

/* printf for the area writer: %li, %ld, %d, %s and %% only. */
static void ob_printf( SAVE_BLOB *ob, const char *fmt, ... )
{
    va_list args;
    const char *run = fmt;

    va_start( args, fmt );
    while ( *fmt != '\0' )
    {
        if ( *fmt != '%' ) { fmt++; continue; }
        ob_put( ob, run, (size_t)( fmt - run ) );
        fmt++;
        if ( ( fmt[0] == 'l' && ( fmt[1] == 'i' || fmt[1] == 'd' ) ) )
        {
            ob_long( ob, va_arg( args, long ) );
            fmt += 2;
        }
        else if ( fmt[0] == 'd' || fmt[0] == 'i' )
        {
            ob_long( ob, va_arg( args, int ) );
            fmt++;
        }
        else if ( fmt[0] == 's' )
        {
            const char *text = va_arg( args, const char * );
            ob_puts( ob, text ? text : "" );
            fmt++;
        }
        else
        {
            ob_put( ob, "%", 1 );
            if ( *fmt == '%' ) fmt++;
        }
        run = fmt;
    }
    ob_put( ob, run, (size_t)( fmt - run ) );
    va_end( args );
}

static void write_area_file( SAVE_BLOB *ob, void *context );

static void write_area_list( SAVE_BLOB *ob, void *unused )
{
    static const char *const help_files[] = {
        "main.hlp", "class.hlp", "clan.hlp", "immref.hlp", "olc.hlp", "commands.hlp"
    };
    AREA_DATA *pArea;
    size_t i;
    (void)unused;
    for ( i = 0; i < sizeof(help_files) / sizeof(help_files[0]); i++ )
        ob_printf( ob, "%s\n", help_files[i] );
    for( pArea = area_first; pArea != NULL; pArea = pArea->next )
	ob_printf( ob, "%s\n", pArea->filename );
    ob_puts( ob, "$\n" );
}

static bool render_save( SAVE_RENDERER *renderer, void *context, SAVE_BLOB *blob )
{
    memset( blob, 0, sizeof(*blob) );
    renderer( blob, context );
    if ( blob->failed )
    {
        free( blob->data );
        memset( blob, 0, sizeof(*blob) );
        return FALSE;
    }
    return TRUE;
}

/* TRUE when 'name' is a regular file holding exactly these bytes. */
static bool save_unchanged( const char *name, const SAVE_BLOB *blob )
{
    char chunk[8192];
    struct stat st;
    size_t done = 0;
    bool same = FALSE;
    int fd = open( name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK );

    if ( fd < 0 )
        return FALSE;
    if ( fstat( fd, &st ) == 0 && S_ISREG( st.st_mode ) && (size_t)st.st_size == blob->size )
    {
        for ( same = TRUE; same && done < blob->size; )
        {
            size_t want = blob->size - done < sizeof(chunk) ? blob->size - done : sizeof(chunk);
            ssize_t got = read( fd, chunk, want );
            if ( got <= 0 || memcmp( chunk, blob->data + done, (size_t)got ) != 0 )
                same = FALSE;
            else
                done += (size_t)got;
        }
    }
    close( fd );
    return same;
}

static int write_save_blob( FILE *fp, void *context )
{
    const SAVE_BLOB *blob = context;
    return fwrite( blob->data, 1, blob->size, fp ) == blob->size ? 0 : -1;
}

/* Render, skip if identical, otherwise replace atomically. */
static enum atomic_save_result save_rendered( const char *name, bool list,
    SAVE_RENDERER *renderer, void *context, struct atomic_save_error *error )
{
    enum atomic_save_result result;
    SAVE_BLOB blob;

    error->stage = NULL;
    error->number = 0;
    error->cleanup_number = 0;
    if ( !render_save( renderer, context, &blob ) )
    {
        error->stage = "serialize";
        error->number = ENOMEM;
        return ATOMIC_SAVE_FAILED;
    }
    file_reserve_close();
    if ( save_unchanged( name, &blob ) )
        result = ATOMIC_SAVE_OK;
    else if ( list )
        result = atomic_save_area_list( ".", write_save_blob, &blob, error );
    else
        result = atomic_save_area( ".", name, write_save_blob, &blob, error );
    file_reserve_open();
    free( blob.data );
    return result;
}

/* Replace area.lst atomically: a torn list stops the whole world loading. */
bool save_area_list()
{
    struct atomic_save_error error;
    enum atomic_save_result result;

    result = save_rendered( "area.lst", TRUE, write_area_list, NULL, &error );
    report_area_save("area.lst", result, &error);
    return result != ATOMIC_SAVE_FAILED;
}



/*
 * Area file writer.
 *
 * Each save collects the area's prototypes once (one pass per index hash
 * instead of six), then writes them in vnum order so a saved file only
 * changes where the area changed.
 */
typedef struct
{
    MOB_INDEX_DATA  **mobs;
    OBJ_INDEX_DATA  **objs;
    ROOM_INDEX_DATA **rooms;
    size_t nmobs, nobjs, nrooms;
} AREA_PROTOTYPES;

static int cmp_mob_vnum( const void *a, const void *b )
{
    long x = (*(MOB_INDEX_DATA * const *)a)->vnum, y = (*(MOB_INDEX_DATA * const *)b)->vnum;
    return ( x > y ) - ( x < y );
}

static int cmp_obj_vnum( const void *a, const void *b )
{
    long x = (*(OBJ_INDEX_DATA * const *)a)->vnum, y = (*(OBJ_INDEX_DATA * const *)b)->vnum;
    return ( x > y ) - ( x < y );
}

static int cmp_room_vnum( const void *a, const void *b )
{
    long x = (*(ROOM_INDEX_DATA * const *)a)->vnum, y = (*(ROOM_INDEX_DATA * const *)b)->vnum;
    return ( x > y ) - ( x < y );
}

static bool push_proto( void ***list, size_t *count, size_t *capacity, void *item )
{
    if ( *count == *capacity )
    {
        size_t grown = *capacity ? *capacity * 2 : 64;
        void **bigger = realloc( *list, grown * sizeof(**list) );
        if ( bigger == NULL )
            return FALSE;
        *list = bigger;
        *capacity = grown;
    }
    (*list)[(*count)++] = item;
    return TRUE;
}

static void free_area_prototypes( AREA_PROTOTYPES *p )
{
    free( p->mobs );
    free( p->objs );
    free( p->rooms );
    memset( p, 0, sizeof(*p) );
}

/*
 * One world index for commands that save many areas: every prototype sorted
 * by (area, vnum), built with one pass over the hash tables. Each area then
 * takes its slice instead of scanning all three tables again.
 */
static struct
{
    bool active;
    AREA_PROTOTYPES all;
} world_index;

static int cmp_area_then_vnum( const void *a, const void *b, int kind )
{
    const void *x = *(void * const *)a, *y = *(void * const *)b;
    const AREA_DATA *ax, *ay;
    long vx, vy;

    if ( kind == 0 )
    {
        ax = ((const MOB_INDEX_DATA *)x)->area; vx = ((const MOB_INDEX_DATA *)x)->vnum;
        ay = ((const MOB_INDEX_DATA *)y)->area; vy = ((const MOB_INDEX_DATA *)y)->vnum;
    }
    else if ( kind == 1 )
    {
        ax = ((const OBJ_INDEX_DATA *)x)->area; vx = ((const OBJ_INDEX_DATA *)x)->vnum;
        ay = ((const OBJ_INDEX_DATA *)y)->area; vy = ((const OBJ_INDEX_DATA *)y)->vnum;
    }
    else
    {
        ax = ((const ROOM_INDEX_DATA *)x)->area; vx = ((const ROOM_INDEX_DATA *)x)->vnum;
        ay = ((const ROOM_INDEX_DATA *)y)->area; vy = ((const ROOM_INDEX_DATA *)y)->vnum;
    }
    if ( ax != ay )
        return ( (uintptr_t)ax > (uintptr_t)ay ) - ( (uintptr_t)ax < (uintptr_t)ay );
    return ( vx > vy ) - ( vx < vy );
}
static int cmp_world_mob( const void *a, const void *b )  { return cmp_area_then_vnum( a, b, 0 ); }
static int cmp_world_obj( const void *a, const void *b )  { return cmp_area_then_vnum( a, b, 1 ); }
static int cmp_world_room( const void *a, const void *b ) { return cmp_area_then_vnum( a, b, 2 ); }

static bool collect_matching( AREA_DATA *pArea, AREA_PROTOTYPES *p );

/* Start a multi-area save. Without the index (out of memory) each area
 * simply scans the tables itself, as a single-area save does. */
static void world_index_begin( void )
{
    if ( world_index.active )
        return;
    if ( !collect_matching( NULL, &world_index.all ) )
        return;
    if ( world_index.all.nmobs )
        qsort( world_index.all.mobs, world_index.all.nmobs, sizeof(void *), cmp_world_mob );
    if ( world_index.all.nobjs )
        qsort( world_index.all.objs, world_index.all.nobjs, sizeof(void *), cmp_world_obj );
    if ( world_index.all.nrooms )
        qsort( world_index.all.rooms, world_index.all.nrooms, sizeof(void *), cmp_world_room );
    world_index.active = TRUE;
}

static void free_area_prototypes( AREA_PROTOTYPES *p );

static void world_index_end( void )
{
    if ( world_index.active )
        free_area_prototypes( &world_index.all );
    world_index.active = FALSE;
}

/* The [first, last) run of 'list' whose items belong to pArea. */
#define AREA_SLICE( list, count, type, pArea, out, outcount )                  \
    do {                                                                        \
        size_t lo_ = 0, hi_ = (count);                                          \
        while ( lo_ < hi_ ) {                                                   \
            size_t mid_ = lo_ + ( hi_ - lo_ ) / 2;                              \
            if ( (uintptr_t)((type *)(list)[mid_])->area < (uintptr_t)(pArea) ) \
                lo_ = mid_ + 1;                                                 \
            else hi_ = mid_;                                                    \
        }                                                                       \
        hi_ = lo_;                                                              \
        while ( hi_ < (count) && ((type *)(list)[hi_])->area == (pArea) ) hi_++;\
        (out) = (void *)( (list) + lo_ );                                       \
        (outcount) = hi_ - lo_;                                                 \
    } while ( 0 )

static bool collect_matching( AREA_DATA *pArea, AREA_PROTOTYPES *p )
{
    size_t cm = 0, co = 0, cr = 0;
    int iHash;

    memset( p, 0, sizeof(*p) );
    for ( iHash = 0; iHash < MAX_KEY_HASH; iHash++ )
    {
        MOB_INDEX_DATA *pMob;
        OBJ_INDEX_DATA *pObj;
        ROOM_INDEX_DATA *pRoom;

        for ( pMob = mob_index_hash[iHash]; pMob != NULL; pMob = pMob->next )
            if ( ( pArea == NULL || pMob->area == pArea )
              && !push_proto( (void ***)&p->mobs, &p->nmobs, &cm, pMob ) )
                goto failed;
        for ( pObj = obj_index_hash[iHash]; pObj != NULL; pObj = pObj->next )
            if ( ( pArea == NULL || pObj->area == pArea )
              && !push_proto( (void ***)&p->objs, &p->nobjs, &co, pObj ) )
                goto failed;
        for ( pRoom = room_index_hash[iHash]; pRoom != NULL; pRoom = pRoom->next )
            if ( ( pArea == NULL || pRoom->area == pArea )
              && !push_proto( (void ***)&p->rooms, &p->nrooms, &cr, pRoom ) )
                goto failed;
    }
    return TRUE;

failed:
    free_area_prototypes( p );
    return FALSE;
}

/* The area's prototypes in vnum order. 'owned' says whether the arrays must
 * be freed (FALSE when they are slices of the world index). */
static bool collect_area_prototypes( AREA_DATA *pArea, AREA_PROTOTYPES *p, bool *owned )
{
    if ( world_index.active )
    {
        AREA_SLICE( world_index.all.mobs,  world_index.all.nmobs,  MOB_INDEX_DATA,  pArea, p->mobs,  p->nmobs );
        AREA_SLICE( world_index.all.objs,  world_index.all.nobjs,  OBJ_INDEX_DATA,  pArea, p->objs,  p->nobjs );
        AREA_SLICE( world_index.all.rooms, world_index.all.nrooms, ROOM_INDEX_DATA, pArea, p->rooms, p->nrooms );
        *owned = FALSE;
        return TRUE;
    }
    if ( !collect_matching( pArea, p ) )
        return FALSE;
    if ( p->nmobs )  qsort( p->mobs,  p->nmobs,  sizeof(*p->mobs),  cmp_mob_vnum );
    if ( p->nobjs )  qsort( p->objs,  p->nobjs,  sizeof(*p->objs),  cmp_obj_vnum );
    if ( p->nrooms ) qsort( p->rooms, p->nrooms, sizeof(*p->rooms), cmp_room_vnum );
    *owned = TRUE;
    return TRUE;
}

static const char *olc_text( const char *str )
{
    return str != NULL ? str : "";
}

/* Write a string field without carriage returns or tildes (a tilde would end
 * the field early). No fixed buffer, so long descriptions are never cut. */
static void fwrite_field( SAVE_BLOB *ob, const char *str )
{
    /* Copy whole runs between the skipped characters, not byte by byte. */
    for ( str = olc_text( str ); *str != '\0'; )
    {
        size_t run = strcspn( str, "\r~" );
        ob_put( ob, str, run );
        str += run;
        if ( *str != '\0' )
            str++;
    }
    ob_puts( ob, "~\n" );
}

/* The loader prepends, so write lists last-first to keep their order. */
static void save_extra_descr( SAVE_BLOB *ob, EXTRA_DESCR_DATA *ed )
{
    if ( ed == NULL )
        return;
    save_extra_descr( ob, ed->next );
    ob_puts( ob, "E\n" );
    fwrite_field( ob, ed->keyword );
    fwrite_field( ob, ed->description );
}

static void save_obj_affects( SAVE_BLOB *ob, AFFECT_DATA *pAf )
{
    if ( pAf == NULL )
        return;
    save_obj_affects( ob, pAf->next );
    ob_printf( ob, "A\n%li %li\n", pAf->location, pAf->modifier );
}

static void save_mobiles( SAVE_BLOB *ob, const AREA_PROTOTYPES *p )
{
    size_t i;

    ob_printf( ob, "#MOBILES\n" );
    for ( i = 0; i < p->nmobs; i++ )
    {
        MOB_INDEX_DATA *pMob = p->mobs[i];

        ob_printf( ob, "#%li\n", pMob->vnum );
        fwrite_field( ob, pMob->player_name );
        fwrite_field( ob, pMob->short_descr );
        fwrite_field( ob, pMob->long_descr );
        fwrite_field( ob, pMob->description );
        ob_printf( ob, "%li %li 0 S\n", pMob->act, pMob->affected_by );
        /* Hitroll, ac, dice, gold and positions are unused by the loader. */
        ob_printf( ob, "%li 0 0 0d0+0 0d0+0\n", pMob->level );
        ob_printf( ob, "0 0\n0 0 %li\n", pMob->sex );
    }
    ob_printf( ob, "#0\n\n\n\n" );
}

static long save_spell_slot( long sn )
{
    return olc_spell_name( sn ) != NULL ? sn_lookup( sn ) : 0;
}

static void save_objects( SAVE_BLOB *ob, const AREA_PROTOTYPES *p )
{
    size_t i;

    ob_printf( ob, "#OBJECTS\n" );
    for ( i = 0; i < p->nobjs; i++ )
    {
        OBJ_INDEX_DATA *pObj = p->objs[i];
        long v1 = pObj->value[1], v2 = pObj->value[2], v3 = pObj->value[3];

        ob_printf( ob, "#%li\n", pObj->vnum );
        fwrite_field( ob, pObj->name );
        fwrite_field( ob, pObj->short_descr );
        fwrite_field( ob, pObj->description );
        ob_printf( ob, "~\n" );
        ob_printf( ob, "%li %li %li\n", pObj->item_type, pObj->extra_flags, pObj->wear_flags );

        /* Spells are stored as slot numbers (the loader maps them back). */
        switch ( pObj->item_type )
        {
        case ITEM_PILL: case ITEM_POTION: case ITEM_SCROLL:
            v1 = save_spell_slot( v1 );
            v2 = save_spell_slot( v2 );
            v3 = save_spell_slot( v3 );
            break;
        case ITEM_STAFF: case ITEM_WAND:
            v3 = save_spell_slot( v3 );
            break;
        }
        ob_printf( ob, "%li %li %li %li\n", pObj->value[0], v1, v2, v3 );
        ob_printf( ob, "%li %li 0\n", pObj->weight, pObj->cost );

        save_obj_affects( ob, pObj->affected );
        save_extra_descr( ob, pObj->extra_descr );
        if ( pObj->spectype > 0 )
        {
            ob_puts( ob, "Q\n" );
            fwrite_field( ob, pObj->chpoweron );
            fwrite_field( ob, pObj->chpoweroff );
            fwrite_field( ob, pObj->chpoweruse );
            fwrite_field( ob, pObj->victpoweron );
            fwrite_field( ob, pObj->victpoweroff );
            fwrite_field( ob, pObj->victpoweruse );
            ob_printf( ob, "%li %li\n", pObj->spectype, pObj->specpower );
        }
    }
    ob_printf( ob, "#0\n\n\n\n" );
}

/* Door encoding read by load_rooms: 0 no door, else 1 + pick + 2*bash + 4*pass. */
static int door_locks( long flags )
{
    if ( !IS_SET( flags, EX_ISDOOR ) )
        return 0;
    return 1 + ( IS_SET( flags, EX_PICKPROOF ) ? 1 : 0 )
             + ( IS_SET( flags, EX_BASHPROOF ) ? 2 : 0 )
             + ( IS_SET( flags, EX_PASSPROOF ) ? 4 : 0 );
}

static void save_roomtext( SAVE_BLOB *ob, ROOMTEXT_DATA *pRt )
{
    if ( pRt == NULL )
        return;
    save_roomtext( ob, pRt->next );
    ob_puts( ob, "T\n" );
    fwrite_field( ob, pRt->input );
    fwrite_field( ob, pRt->output );
    fwrite_field( ob, pRt->choutput );
    fwrite_field( ob, pRt->name );
    ob_printf( ob, "%li %li %li\n", pRt->type, pRt->power, pRt->mob );
}

static void save_rooms( SAVE_BLOB *ob, const AREA_PROTOTYPES *p )
{
    size_t i;
    int door;

    ob_printf( ob, "#ROOMS\n" );
    for ( i = 0; i < p->nrooms; i++ )
    {
        ROOM_INDEX_DATA *pRoom = p->rooms[i];
        TRAP_DATA *trap = pRoom->trap;

        ob_printf( ob, "#%li\n", pRoom->vnum );
        fwrite_field( ob, pRoom->name );
        fwrite_field( ob, pRoom->description );
        ob_printf( ob, "0 %li %li\n", pRoom->room_flags, pRoom->sector_type );

        save_extra_descr( ob, pRoom->extra_descr );
        for ( door = 0; door < MAX_DIR; door++ )
        {
            EXIT_DATA *pExit = pRoom->exit[door];

            if ( pExit == NULL || pExit->to_room == NULL )
                continue;
            ob_printf( ob, "D%d\n", door );
            fwrite_field( ob, pExit->description );
            fwrite_field( ob, pExit->keyword );
            ob_printf( ob, "%d %li %li\n", door_locks( pExit->rs_flags ), pExit->key,
                     pExit->to_room->vnum );
        }
        save_roomtext( ob, pRoom->roomtext );
        if ( trap != NULL )
        {
            ob_puts( ob, "P\n" );
            fwrite_field( ob, trap->charmess );
            fwrite_field( ob, trap->roommess );
            fwrite_field( ob, trap->dammess );
            ob_printf( ob, "%li %li %li %li %li %li %li %li\n",
                trap->trapbits, trap->diff, trap->lodam, trap->hidam,
                trap->numhits, trap->spellsn, trap->movevnum, trap->summonvnum );
        }
        ob_printf( ob, "S\n" );
    }
    ob_printf( ob, "#0\n\n\n\n" );
}

static void save_specials( SAVE_BLOB *ob, const AREA_PROTOTYPES *p )
{
    size_t i;

    ob_printf( ob, "#SPECIALS\n" );
    for ( i = 0; i < p->nmobs; i++ )
        if ( p->mobs[i]->spec_fun != NULL && p->mobs[i]->spec_name != NULL
          && p->mobs[i]->spec_name[0] != '\0' )
            ob_printf( ob, "M %li %s Load to: %s\n", p->mobs[i]->vnum,
                     p->mobs[i]->spec_name, olc_text( p->mobs[i]->short_descr ) );
    ob_printf( ob, "S\n\n\n\n" );
}

static void save_resets( SAVE_BLOB *ob, AREA_DATA *pArea, const AREA_PROTOTYPES *p )
{
    RESET_DATA *pReset;
    bool have_mob = FALSE;
    size_t i;
    int door;

    ob_printf( ob, "#RESETS\n" );

    /* Closed and locked doors. */
    for ( i = 0; i < p->nrooms; i++ )
        for ( door = 0; door < MAX_DIR; door++ )
        {
            EXIT_DATA *pExit = p->rooms[i]->exit[door];
            if ( pExit && pExit->to_room
              && ( IS_SET( pExit->rs_flags, EX_CLOSED ) || IS_SET( pExit->rs_flags, EX_LOCKED ) ) )
                ob_printf( ob, "D 0 %li %d %d\n", p->rooms[i]->vnum, door,
                         IS_SET( pExit->rs_flags, EX_LOCKED ) ? 2 : 1 );
        }

    for ( pReset = pArea->reset_first; pReset; pReset = pReset->next )
    {
        switch ( pReset->command )
        {
        default:
            bug( "Save_resets: bad command %c.", pReset->command );
            break;
        case 'M':
            have_mob = TRUE;
            ob_printf( ob, "M 0 %li %li %li\n", pReset->arg1, pReset->arg2, pReset->arg3 );
            break;
        case 'O':
            ob_printf( ob, "O 0 %li 0 %li\n", pReset->arg1, pReset->arg3 );
            break;
        case 'P':
            ob_printf( ob, "P 0 %li 0 %li\n", pReset->arg1, pReset->arg3 );
            break;
        case 'G':
        case 'E':
            if ( pReset->command == 'G' )
                ob_printf( ob, "G 0 %li 0\n", pReset->arg1 );
            else
                ob_printf( ob, "E 0 %li 0 %li\n", pReset->arg1, pReset->arg3 );
            if ( !have_mob )
                bug( "Save_resets: give/equip before any mobile (vnum %li).", pReset->arg1 );
            break;
        case 'D':
            break;
        case 'R':
            ob_printf( ob, "R 0 %li %li\n", pReset->arg1, pReset->arg2 );
            break;
        }
    }

    ob_printf( ob, "S\n\n\n\n" );
}

static void save_shops( SAVE_BLOB *ob, const AREA_PROTOTYPES *p )
{
    size_t i;
    int iTrade;

    ob_printf( ob, "#SHOPS\n" );
    for ( i = 0; i < p->nmobs; i++ )
    {
        SHOP_DATA *pShop = p->mobs[i]->pShop;

        if ( pShop == NULL )
            continue;
        ob_printf( ob, "%li ", pShop->keeper );
        for ( iTrade = 0; iTrade < MAX_TRADE; iTrade++ )
            ob_printf( ob, "%li ", pShop->buy_type[iTrade] != ITEM_NONE ? pShop->buy_type[iTrade] : 0 );
        ob_printf( ob, "%li %li ", pShop->profit_buy, pShop->profit_sell );
        ob_printf( ob, "%li %li\n", pShop->open_hour, pShop->close_hour );
    }
    ob_printf( ob, "0\n\n\n\n" );
}



static void write_area_file( SAVE_BLOB *ob, void *context )
{
    AREA_DATA *pArea = context;
    AREA_PROTOTYPES protos;
    bool owned;

    if ( !collect_area_prototypes( pArea, &protos, &owned ) )
    {
        ob->failed = TRUE;
        return;
    }

    ob_printf( ob, "#AREADATA\n" );
    ob_printf( ob, "Name        " );
    fwrite_field( ob, pArea->name );
    ob_printf( ob, "Builders    " );
    fwrite_field( ob, pArea->builders );
    ob_printf( ob, "VNUMs       %li %li\n",      pArea->lvnum, pArea->uvnum );
    ob_printf( ob, "End\n\n\n\n" );

    save_mobiles( ob, &protos );
    save_objects( ob, &protos );
    save_rooms( ob, &protos );
    save_specials( ob, &protos );
    save_resets( ob, pArea, &protos );
    save_shops( ob, &protos );

    ob_printf( ob, "#$\n" );
    if ( owned )
        free_area_prototypes( &protos );
}
/* Write to a temporary file and rename it over the area, so a crash or full
 * disk mid-save leaves the previous file intact. FALSE means not saved. */
bool save_area( AREA_DATA *pArea )
{
    struct atomic_save_error error = { NULL, 0, 0 };
    enum atomic_save_result result;

    if ( !atomic_save_area_name_valid( pArea->filename ) )
    {
	error.stage = "filename";
	report_area_save( pArea->filename ? pArea->filename : "(null)",
	    ATOMIC_SAVE_FAILED, &error );
	return FALSE;
    }
    result = save_rendered( pArea->filename, FALSE, write_area_file, pArea, &error );
    report_area_save( pArea->filename, result, &error );
    return result != ATOMIC_SAVE_FAILED;
}



void do_asave( CHAR_DATA *ch, char *argument )
{
    char arg1 [MAX_INPUT_LENGTH];
    AREA_DATA *pArea;
    int value;

    if ( ch == NULL )       /* Do an autosave */
    {
        save_area_list();
        world_index_begin();
        for( pArea = area_first; pArea != NULL; pArea = pArea->next )
        {
            /* An unsaved area keeps its flag for the next attempt. */
            if ( save_area( pArea ) )
                REMOVE_BIT( pArea->area_flags, AREA_CHANGED );
        }
        world_index_end();
        return;
    }

    smash_tilde( argument );
    strcpy( arg1, argument );

    if ( arg1[0] == '\0' )
    {
    send_to_char( "Syntax:\n\r", ch );
    send_to_char( "  asave list     - saves the area.lst file\n\r",    ch );
    send_to_char( "  asave zone     - saves the zone you're in\n\r",     ch );
    send_to_char( "  asave changed  - saves all changed zones\n\r",    ch );
    send_to_char( "  asave world    - saves the world! (db dump)\n\r", ch );
    send_to_char( "\n\r", ch );
        return;
    }

    /*
     * Snarf the value (which need not be numeric).
     */
    value = atoi( arg1 );

    if ( ( pArea = get_area_data( value ) ) == NULL && is_number( arg1 ) )
    {
        send_to_char( "That area does not exist.\n\r", ch );
        return;
    }

    if ( is_number( arg1 ) )
    {
        if ( !save_area_list() )
            send_to_char( "area.lst was NOT saved; see the log.\n\r", ch );
        if ( save_area( pArea ) )
        {
            REMOVE_BIT( pArea->area_flags, AREA_CHANGED );
            send_to_char( "Area saved.\n\r", ch );
        }
        else
            send_to_char( "Area was NOT saved; see the log.\n\r", ch );
        return;
    }

    if ( !str_cmp( "world", arg1 ) || !str_cmp( "all", arg1 ) )
    {
        int failed = save_area_list() ? 0 : 1;
        char buf[MAX_INPUT_LENGTH];

        world_index_begin();
        for( pArea = area_first; pArea != NULL; pArea = pArea->next )
        {
            if ( save_area( pArea ) )
                REMOVE_BIT( pArea->area_flags, AREA_CHANGED );
            else
                ++failed;
        }
        world_index_end();
        if ( failed )
        {
            snprintf( buf, sizeof(buf),
                "World save incomplete: %d file(s) NOT saved; see the log.\n\r", failed );
            send_to_char( buf, ch );
            return;
        }
        send_to_char( "You saved the world.\n\r", ch );
	send_to_all_char( "Database saved.\n\r" );
        return;
    }

    if ( !str_cmp( "changed", arg1 ) )
    {
        char buf[MAX_INPUT_LENGTH];

        if ( !save_area_list() )
            send_to_char( "area.lst was NOT saved; see the log.\n\r", ch );

        send_to_char( "Saved zones:\n\r", ch );
        sprintf( buf, "None.\n\r" );

        world_index_begin();
        for( pArea = area_first; pArea != NULL; pArea = pArea->next )
        {
            if ( IS_SET(pArea->area_flags, AREA_CHANGED) )
            {
                bool saved = save_area( pArea );
                snprintf( buf, sizeof(buf), "%24s - '%s'%s\n\r", pArea->name,
                    pArea->filename, saved ? "" : "  NOT SAVED, see the log" );
                send_to_char( buf, ch );
                if ( saved )
                    REMOVE_BIT( pArea->area_flags, AREA_CHANGED );
            }
        }
        world_index_end();
        if ( !str_cmp( buf, "None.\n\r" ) )
             send_to_char( buf, ch );
        return;
    }

    if ( !str_cmp( arg1, "list" ) )
    {
      send_to_char( save_area_list() ? "area.lst saved.\n\r"
          : "area.lst was NOT saved; see the log.\n\r", ch );
      return;
    }

    if ( !str_cmp( arg1, "zone" ) )
    {
      if ( !save_area_list() )
          send_to_char( "area.lst was NOT saved; see the log.\n\r", ch );
      /* 'pArea' here is get_area_data(atoi("zone")), i.e. area 0 or NULL. */
      pArea = ch->in_room->area;
      if ( !save_area( pArea ) )
      {
          send_to_char( "Zone was NOT saved; see the log.\n\r", ch );
          return;
      }
      REMOVE_BIT( pArea->area_flags, AREA_CHANGED );
      send_to_char( "Zone saved.\n\r", ch );
      return;
    }

    do_asave( ch, "" );
    return;
}



void do_arealist( CHAR_DATA *ch, char *argument )
{
    char buf[MAX_STRING_LENGTH];
    AREA_DATA *pArea;

    sprintf( buf, "[%3s] %-32s (%-5s-%5s)   %10s %3s [%s]\n\r",
       "Num", "Area Name", "lvnum", "uvnum", "Filename", "Sec", "Builders" );
    send_to_char( buf, ch );

    for ( pArea = area_first; pArea != NULL; pArea = pArea->next )
    {
    sprintf( buf, "[%3li] %-35s (%-5li-%5li) %13s [%s] \n\r",
        pArea->vnum,
        pArea->name,
        pArea->lvnum,
        pArea->uvnum,
        pArea->filename,
        pArea->builders );
	send_to_char( buf, ch );
    }
    return;
}
