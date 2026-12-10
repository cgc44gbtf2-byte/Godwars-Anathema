/* Secondary Mage: tradition, affinity spheres, the full sphere, sphere ranks
 * and Arete through the atomic lesson API only; never writes the original's
 * spheres, Arete, quintessence or paradox. */
#include <sys/types.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "../../merc.h"
#include "access.h"
#include "player.h"
#include "mage_training.h"
#include "training.h"

static const char *const spheres[]={"correspondence","life","prime","entropy",
    "mind","spirit","forces","matter","time"};
_Static_assert(SPHERE_CORRESPONDENCE==0&&SPHERE_TIME==8,"Native sphere mapping changed");

static const struct { const char *name; long id; } traditions[]={
    {"akashic",101},{"chorus",102},{"ecstasy",103},{"dreamspeakers",104},
    {"euthanatos",105},{"hermes",106},{"ether",107},{"verbena",108},
    {"adepts",109},{"hollow",110}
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

static long sphere(const char *name)
{
    for(long i=0;i<9;i++)if(!strcmp(name,spheres[i]))return i;
    return -1;
}

static void usage(CHAR_DATA *ch)
{
    send_to_char("Use: selfbrid mage\n\r"
        "Tradition (once): selfbrid mage tradition <akashic|chorus|ecstasy|dreamspeakers|"
        "euthanatos|hermes|ether|verbena|adepts|hollow> confirm\n\r"
        "Affinity sphere slot (1 or 2; Hollow Ones also 0): selfbrid mage affinity <slot> <sphere> confirm\n\r"
        "Full sphere (once): selfbrid mage focus <sphere> confirm\n\r"
        "Buy one rank: selfbrid mage <sphere> gain\n\r"
        "Raise Arete: selfbrid mage arete learn\n\r"
        "Ranks cost primal (affinity spheres cheaper), Arete experience, as "
        "natively. Your quintessence and paradox are your Mage parent's own. "
        "Mage powers work once a tradition is chosen.\n\r",ch);
}

static void result(CHAR_DATA *ch,enum hybrid_lesson_result r)
{
    switch(r){
    case HYBRID_LESSON_OK:
        send_to_char("Secondary Mage lesson completed and saved.\n\r",ch);break;
    case HYBRID_LESSON_NO_FUNDS:
        send_to_char("Not enough primal or experience. Nothing changed.\n\r",ch);break;
    case HYBRID_LESSON_AT_CAP:
        send_to_char("That is at its secondary cap. Nothing changed.\n\r",ch);break;
    case HYBRID_LESSON_PREREQUISITE:
        send_to_char("You do not meet the prerequisite. Nothing changed.\n\r",ch);break;
    case HYBRID_LESSON_CHOICE_REQUIRED:
        send_to_char("Choose your tradition and full sphere first. Nothing changed.\n\r",ch);break;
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

int hybrid_mage_training_command(CHAR_DATA *ch,const char *argument)
{
    char args[5][16],tail[16],line[200];
    const char *p=argument?argument:"";
    if(!word(&p,args[0])||strcmp(args[0],"mage"))return 0;
    if(!ch||IS_NPC(ch)||!ch->pcdata)return 1;
    for(int i=1;i<5;i++)if(!word(&p,args[i])){usage(ch);return 1;}
    if(!word(&p,tail)||*tail){usage(ch);return 1;}
    if(ch->class==CLASS_MAGE){
        send_to_char("Mage is your original parent. Use the unchanged native "
                     "spheres and arete commands.\n\r",ch);
        return 1;
    }
    /* The tradition is chosen before the record is live, so read it here. */
    const HYBRID_STATE *s=&ch->pcdata->hybrid;
    if(ch->pcdata->hybrid_present!=1||!hybrid_player_save_valid(ch)||
       s->secondary_class!=CLASS_MAGE){
        send_to_char("You do not have a valid secondary Mage record. "
                     "No conversion or training was performed.\n\r",ch);return 1;
    }
    if(get_trust(ch)<LEV_AWA){
        send_to_char("Secondary Mage training requires the same awakened-tier "
                     "access as native sphere training.\n\r",ch);
        return 1;
    }
    const HYBRID_PROGRESSION *g=&s->secondary_progression;
    HYBRID_LESSON_REQUEST request={0};
    request.parent=CLASS_MAGE;request.tree=HYBRID_TRAIN_SPHERE;
    if(!*args[1]){
        const char *trad="not chosen";
        for(size_t i=0;i<sizeof(traditions)/sizeof(traditions[0]);++i)
            if(s->secondary_build==traditions[i].id)trad=traditions[i].name;
        snprintf(line,sizeof(line),"Secondary Mage: tradition %s; Arete %ld; "
            "full sphere %s; quintessence %ld; paradox %ld.\n\r",trad,g->arete,
            g->full_branch>=0&&g->full_branch<9?spheres[g->full_branch]:"not chosen",
            g->quint[BODY],g->paradox);
        send_to_char(line,ch);
        for(int slot=0;slot<3;++slot)
            if(s->secondary_branches[slot]>=0&&s->secondary_branches[slot]<9){
                snprintf(line,sizeof(line),"Affinity %d: %s.\n\r",slot,
                         spheres[s->secondary_branches[slot]]);
                send_to_char(line,ch);
            }
        for(long i=0;i<9;i++){
            long cap=0;
            if(!hybrid_parent_training_cap(ch,s,CLASS_MAGE,HYBRID_TRAIN_SPHERE,(size_t)i,&cap))
                cap=0;
            long rank=0;
            if(!hybrid_parent_rank_read(ch,s,CLASS_MAGE,HYBRID_TRAIN_SPHERE,(size_t)i,&rank))
                rank=0;
            snprintf(line,sizeof(line),"%-14s: %ld/%ld.\n\r",spheres[i],rank,cap);
            send_to_char(line,ch);
        }
        usage(ch);return 1;
    }
    if(!strcmp(args[1],"tradition")){
        long id=0;
        for(size_t i=0;i<sizeof(traditions)/sizeof(traditions[0]);++i)
            if(!strcmp(args[2],traditions[i].name))id=traditions[i].id;
        if(!id||*args[4]||(*args[3]&&strcmp(args[3],"confirm"))){usage(ch);return 1;}
        if(s->secondary_build){
            send_to_char("Your tradition is already chosen and cannot be changed here.\n\r",ch);
            return 1;
        }
        if(!*args[3]){
            send_to_char("Permanent, free choice. Repeat with confirm to save.\n\r",ch);
            return 1;
        }
        request.action=HYBRID_LESSON_BUILD;request.value=id;
    }else if(!strcmp(args[1],"affinity")){
        long sp=sphere(args[3]);
        if(strlen(args[2])!=1||args[2][0]<'0'||args[2][0]>'2'||sp<0||
           strcmp(args[4],"confirm")){usage(ch);return 1;}
        request.action=HYBRID_LESSON_SPHERE_SELECT;
        request.index=(size_t)(args[2][0]-'0');request.value=sp;
    }else if(!strcmp(args[1],"focus")){
        long sp=sphere(args[2]);
        if(sp<0||*args[4]||(*args[3]&&strcmp(args[3],"confirm"))){usage(ch);return 1;}
        if(g->full_branch!=-1){
            send_to_char("Your full sphere is already chosen and cannot be changed here.\n\r",ch);
            return 1;
        }
        if(!*args[3]){
            send_to_char("Permanent, free choice: that sphere trains to its native cap, "
                         "the others to half. Repeat with confirm to save.\n\r",ch);
            return 1;
        }
        request.action=HYBRID_LESSON_SPECIALIZE;request.value=sp;
    }else if(!strcmp(args[1],"arete")){
        if(strcmp(args[2],"learn")||*args[3]||*args[4]){usage(ch);return 1;}
        request.action=HYBRID_LESSON_ARETE;
    }else{
        long sp=sphere(args[1]);
        if(sp<0||strcmp(args[2],"gain")||*args[3]||*args[4]){usage(ch);return 1;}
        if(g->full_branch==-1){
            send_to_char("Choose and confirm a full sphere before training.\n\r",ch);return 1;
        }
        request.action=HYBRID_LESSON_RANK;request.index=(size_t)sp;
    }
    result(ch,hybrid_training_commit(ch,&request));return 1;
}
