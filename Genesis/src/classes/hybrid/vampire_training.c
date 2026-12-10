/* Secondary Vampire: clan, focus discipline and discipline ranks through the
 * atomic lesson API only; never writes the original's powers[], cland[],
 * vampgen, blood, beast or clan. */
#include <sys/types.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "../../merc.h"
#include "access.h"
#include "player.h"
#include "vampire_training.h"
#include "training.h"

static const struct { const char *name; long id; } disciplines[]={
    {"animalism",DISC_ANIMALISM},{"auspex",DISC_AUSPEX},
    {"celerity",DISC_CELERITY},{"chimerstry",DISC_CHIMERSTRY},
    {"dominate",DISC_DOMINATE},{"fortitude",DISC_FORTITUDE},
    {"necromancy",DISC_NECROMANCY},{"obfuscate",DISC_OBFUSCATE},
    {"obtenebration",DISC_OBTENEBRATION},{"potence",DISC_POTENCE},
    {"presence",DISC_PRESENCE},{"protean",DISC_PROTEAN},
    {"quietus",DISC_QUIETUS},{"serpentis",DISC_SERPENTIS},
    {"thaumaturgy",DISC_THAUMATURGY},{"vicissitude",DISC_VICISSITUDE}
};

/* The nine native autoclass clans; ids are the build registry's. */
static const struct { const char *name; long id; } clans[]={
    {"ventrue",1},{"nosferatu",2},{"brujah",3},{"assamite",4},{"gangrel",5},
    {"serpents",6},{"lasombra",7},{"tzimisce",8},{"ravnos",9}
};

static int word(const char **input,char out[16])
{
    const unsigned char *p=(const unsigned char *)*input;
    size_t n=0;
    while(isspace(*p))++p;
    while(*p&&!isspace(*p)){
        if(n==15)return 0;
        out[n++]=(char)tolower(*p++);
    }
    out[n]='\0';*input=(const char *)p;return 1;
}

static long discipline(const char *name)
{
    for(size_t i=0;i<sizeof(disciplines)/sizeof(disciplines[0]);++i)
        if(!strcmp(name,disciplines[i].name))return disciplines[i].id;
    return -1;
}

static const char *discipline_name(long id)
{
    for(size_t i=0;i<sizeof(disciplines)/sizeof(disciplines[0]);++i)
        if(disciplines[i].id==id)return disciplines[i].name;
    return "none";
}

static void usage(CHAR_DATA *ch)
{
    send_to_char("Use: selfbrid vampire\n\r"
        "Clan (once): selfbrid vampire clan <ventrue|nosferatu|brujah|assamite|"
        "gangrel|serpents|lasombra|tzimisce|ravnos> confirm\n\r"
        "Full discipline (once): selfbrid vampire focus <discipline> confirm\n\r"
        "Buy one rank: selfbrid vampire <discipline> gain\n\r"
        "Ranks cost primal (5 x rank for clan disciplines, 15 x rank otherwise), "
        "as natively. A discipline outside your clan's basics must first be "
        "taught with teachdisc. Your blood, beast and frenzy are your Vampire "
        "parent's own. Vampire powers work once a clan is chosen.\n\r",ch);
}

static void result(CHAR_DATA *ch,enum hybrid_lesson_result r)
{
    switch(r){
    case HYBRID_LESSON_OK:
        send_to_char("Secondary Vampire lesson completed and saved.\n\r",ch);break;
    case HYBRID_LESSON_NO_FUNDS:
        send_to_char("Not enough primal. Nothing changed.\n\r",ch);break;
    case HYBRID_LESSON_AT_CAP:
        send_to_char("That is at its secondary cap. Nothing changed.\n\r",ch);break;
    case HYBRID_LESSON_NEEDS_TEACHER:
        send_to_char("You do not know that discipline yet; a Vampire with it at "
                     "rank 3 can teach it (teachdisc). Nothing changed.\n\r",ch);break;
    case HYBRID_LESSON_PREREQUISITE:
        send_to_char("You do not meet the prerequisite. Nothing changed.\n\r",ch);break;
    case HYBRID_LESSON_CHOICE_REQUIRED:
        send_to_char("Choose your clan and full discipline first. Nothing changed.\n\r",ch);break;
    case HYBRID_LESSON_UNCHANGED:
        send_to_char("That choice is already selected. Nothing changed.\n\r",ch);break;
    case HYBRID_LESSON_SAVE_PENDING:
        send_to_char("Primary save recovery is pending. Wait before another lesson.\n\r",ch);break;
    case HYBRID_LESSON_SAVE_FAILED:
        send_to_char("The save failed. No lesson or payment was applied. "
                     "Wait for primary save recovery before retrying.\n\r",ch);break;
    case HYBRID_LESSON_SAVE_UNCERTAIN:
        send_to_char("Lesson/payment applied; save durability is pending. "
                     "Do not repeat; wait for primary save recovery.\n\r",ch);break;
    default:
        send_to_char("Lesson refused. Be connected in your own body, standing, "
                     "out of combat, with valid training data and a valid "
                     "choice. Nothing changed.\n\r",ch);break;
    }
}

int hybrid_vampire_training_command(CHAR_DATA *ch,const char *argument)
{
    char args[4][16],tail[16],line[200];
    const char *p=argument?argument:"";
    if(!word(&p,args[0])||strcmp(args[0],"vampire"))return 0;
    if(!ch||IS_NPC(ch)||!ch->pcdata)return 1;
    for(int i=1;i<4;i++)if(!word(&p,args[i])){usage(ch);return 1;}
    if(!word(&p,tail)||*tail){usage(ch);return 1;}
    if(ch->class==CLASS_VAMPIRE){
        send_to_char("Vampire is your original parent. Use the unchanged native "
                     "discipline command.\n\r",ch);
        return 1;
    }
    /* The clan is chosen before the record is live, so read it here. */
    const HYBRID_STATE *s=&ch->pcdata->hybrid;
    if(ch->pcdata->hybrid_present!=1||!hybrid_player_save_valid(ch)||
       s->secondary_class!=CLASS_VAMPIRE){
        send_to_char("You do not have a valid secondary Vampire record. "
                     "No conversion or training was performed.\n\r",ch);return 1;
    }
    const HYBRID_PROGRESSION *g=&s->secondary_progression;
    HYBRID_LESSON_REQUEST request={0};
    request.parent=CLASS_VAMPIRE;request.tree=HYBRID_TRAIN_DISCIPLINE;
    if(!*args[1]){
        const char *clan="not chosen";
        for(size_t i=0;i<sizeof(clans)/sizeof(clans[0]);++i)
            if(s->secondary_build==clans[i].id)clan=clans[i].name;
        snprintf(line,sizeof(line),"Secondary Vampire: clan %s; generation %ld; "
            "blood %ld/%ld; beast %ld; full discipline %s.\n\r",clan,
            s->secondary_generation,s->secondary_blood[BLOOD_CURRENT],
            s->secondary_blood[BLOOD_POOL],s->secondary_beast,
            g->full_branch>=0?discipline_name(g->full_branch):"not chosen");
        send_to_char(line,ch);
        for(size_t i=0;i<sizeof(disciplines)/sizeof(disciplines[0]);++i){
            long cap=0,raw=s->secondary_powers[disciplines[i].id];
            if(!hybrid_parent_training_cap(ch,s,CLASS_VAMPIRE,HYBRID_TRAIN_DISCIPLINE,
                                           (size_t)disciplines[i].id,&cap))cap=0;
            if(raw==0){
                snprintf(line,sizeof(line),"%-14s: not known (teachdisc).\n\r",
                         disciplines[i].name);
            }else{
                snprintf(line,sizeof(line),"%-14s: %ld/%ld%s.\n\r",disciplines[i].name,
                         raw>0?raw:0,cap,raw<0?" (untrained)":"");
            }
            send_to_char(line,ch);
        }
        usage(ch);return 1;
    }
    if(!strcmp(args[1],"clan")){
        long id=0;
        for(size_t i=0;i<sizeof(clans)/sizeof(clans[0]);++i)
            if(!strcmp(args[2],clans[i].name))id=clans[i].id;
        if(!id||(*args[3]&&strcmp(args[3],"confirm"))){usage(ch);return 1;}
        if(s->secondary_build){
            send_to_char("Your clan is already chosen and cannot be changed here.\n\r",ch);
            return 1;
        }
        if(!*args[3]){
            send_to_char("Permanent, free choice: your three clan disciplines train "
                         "cheaper and higher. This is not clan membership. Repeat "
                         "with confirm to save.\n\r",ch);
            return 1;
        }
        request.action=HYBRID_LESSON_BUILD;request.value=id;
    }else if(!strcmp(args[1],"focus")){
        long d=discipline(args[2]);
        if(d<0||(*args[3]&&strcmp(args[3],"confirm"))){usage(ch);return 1;}
        if(!s->secondary_build){
            send_to_char("Choose and confirm a clan first.\n\r",ch);return 1;
        }
        if(g->full_branch!=-1){
            send_to_char("Your full discipline is already chosen and cannot be changed here.\n\r",ch);
            return 1;
        }
        if(!*args[3]){
            send_to_char("Permanent, free choice: that discipline trains to its native "
                         "cap, the others to half. Repeat with confirm to save.\n\r",ch);
            return 1;
        }
        request.action=HYBRID_LESSON_SPECIALIZE;request.value=d;
    }else{
        long d=discipline(args[1]);
        if(d<0||strcmp(args[2],"gain")||*args[3]){usage(ch);return 1;}
        if(!s->secondary_build||g->full_branch==-1){
            send_to_char("Choose and confirm a clan and a full discipline before training.\n\r",ch);
            return 1;
        }
        request.action=HYBRID_LESSON_RANK;request.index=(size_t)d;
    }
    result(ch,hybrid_training_commit(ch,&request));return 1;
}
