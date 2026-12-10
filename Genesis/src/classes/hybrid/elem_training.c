/* Secondary Elementalist elements: paid ranks, the permanent full element and
 * its attunement, all through the atomic lesson API; never writes the
 * original's pcdata->powers[], which its own class uses. */
#include <sys/types.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "../../merc.h"
#include "access.h"
#include "elem_training.h"
#include "training.h"

static const char *const names[]={"fire","water","earth","wind","sun","moon",
                                  "time","infinity"};
_Static_assert(ELEM_FIRE==1&&ELEM_WATER==2&&ELEM_EARTH==3&&ELEM_WIND==4&&
               ELEM_SUN==5&&ELEM_MOON==6&&ELEM_TIME==7&&ELEM_INFIN==8,
               "Native element mapping changed");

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

/* Native element index (ELEM_FIRE..ELEM_INFIN), or -1. */
static long element(const char *name)
{
    for(int i=0;i<8;i++)if(!strcmp(name,names[i]))return ELEM_FIRE+i;
    return -1;
}

static const char *element_name(long e)
{
    return e>=ELEM_FIRE&&e<=ELEM_INFIN?names[e-ELEM_FIRE]:"not selected";
}

static void usage(CHAR_DATA *ch)
{
    send_to_char("Use: selfbrid element | selfbrid element <element>\n\r"
        "Choose a permanent full element: selfbrid element focus <element>\n\r"
        "Confirm the free choice: selfbrid element focus <element> confirm\n\r"
        "Buy one rank: selfbrid element <element> gain\n\r"
        "Once every element is at its cap: selfbrid element attune confirm\n\r"
        "The full element trains to 8 and the others to 4, at 10 x next rank "
        "primal, as native elemskill. Attuning is free and permanent: the full "
        "element rises to 10, its opposite falls to 3, and training ends.\n\r",ch);
}

static void result(CHAR_DATA *ch,enum hybrid_lesson_result r)
{
    switch(r){
    case HYBRID_LESSON_OK:
        send_to_char("Secondary Elementalist lesson completed and saved.\n\r",ch);break;
    case HYBRID_LESSON_NO_FUNDS:
        send_to_char("Not enough primal for the next element rank. Nothing changed.\n\r",ch);break;
    case HYBRID_LESSON_AT_CAP:
        send_to_char("That element is at its secondary cap (or your attunement "
                     "ended training). Nothing changed.\n\r",ch);break;
    case HYBRID_LESSON_SAVE_PENDING:
        send_to_char("Primary save recovery is pending. Wait before another lesson.\n\r",ch);break;
    case HYBRID_LESSON_SAVE_FAILED:
        send_to_char("The save failed. No lesson or payment was applied. "
                     "Wait for primary save recovery before retrying.\n\r",ch);break;
    case HYBRID_LESSON_SAVE_UNCERTAIN:
        send_to_char("Lesson/payment applied; save durability is pending. "
                     "Do not repeat; wait for primary save recovery.\n\r",ch);break;
    case HYBRID_LESSON_UNCHANGED:
        send_to_char("That choice is already selected. Nothing changed.\n\r",ch);break;
    default:
        send_to_char("Lesson refused. Be connected in your own body, standing, "
                     "out of combat, with valid training data (attuning needs "
                     "every element at its cap). Nothing changed.\n\r",ch);break;
    }
}

static void display(CHAR_DATA *ch,const HYBRID_STATE *s,long e)
{
    long cap=0;
    if(!hybrid_parent_training_cap(ch,s,CLASS_ELEM,HYBRID_TRAIN_ELEMENT,(size_t)e,&cap))
        return;
    long rank=hybrid_power_rank(ch,CLASS_ELEM,HYBRID_TRAIN_ELEMENT,(size_t)e);
    char line[192];
    if(rank<cap && !s->secondary_powers[ELEM_CHOICE])
        snprintf(line,sizeof(line),"%-8s: %ld/%ld; next rank costs %ld primal.\n\r",
            names[e-ELEM_FIRE],rank,cap,10*(rank+1));
    else
        snprintf(line,sizeof(line),"%-8s: %ld/%ld; at cap.\n\r",
            names[e-ELEM_FIRE],rank,cap);
    send_to_char(line,ch);
}

int hybrid_elem_training_command(CHAR_DATA *ch,const char *argument)
{
    char args[4][16],tail[16],line[200];
    const char *p=argument?argument:"";
    if(!word(&p,args[0])||strcmp(args[0],"element"))return 0;
    if(!ch||IS_NPC(ch)||!ch->pcdata)return 1;
    for(int i=1;i<4;i++)if(!word(&p,args[i])){usage(ch);return 1;}
    if(!word(&p,tail)||*tail){usage(ch);return 1;}
    if(ch->class==CLASS_ELEM){
        send_to_char("Elementalist is your original parent. Use the unchanged "
                     "native elemskill command.\n\r",ch);
        return 1;
    }
    const HYBRID_STATE *s=hybrid_live_secondary(ch);
    if(!s||s->secondary_class!=CLASS_ELEM){
        send_to_char("You do not have a valid secondary Elementalist record. "
                     "No conversion or training was performed.\n\r",ch);return 1;
    }
    if(get_trust(ch)<LEV_AWA){
        send_to_char("Secondary Elementalist training requires the same "
                     "awakened-tier access as native elemskill.\n\r",ch);
        return 1;
    }
    long focus=s->secondary_progression.full_branch;
    long choice=s->secondary_powers[ELEM_CHOICE];
    if(!*args[1]){
        snprintf(line,sizeof(line),"Secondary Elementalist; full element: %s; %s.\n\r",
                 element_name(focus),choice?"attuned":"not attuned");
        send_to_char(line,ch);
        for(long e=ELEM_FIRE;e<=ELEM_INFIN;e++)display(ch,s,e);
        if(!hybrid_secondary_ranks_valid(s))
            send_to_char("Stored training exceeds policy caps; staff review is required before lessons.\n\r",ch);
        usage(ch);return 1;
    }
    long selected=element(args[1]);
    if(selected>0&&!*args[2]&&!*args[3]){
        display(ch,s,selected);usage(ch);return 1;
    }
    if(!hybrid_secondary_ranks_valid(s)){
        send_to_char("Stored training needs staff review; nothing was normalized or charged.\n\r",ch);
        return 1;
    }
    HYBRID_LESSON_REQUEST request={0};
    request.parent=CLASS_ELEM;request.tree=HYBRID_TRAIN_ELEMENT;
    if(!strcmp(args[1],"focus")){
        selected=element(args[2]);
        if(selected<0||(*args[3]&&strcmp(args[3],"confirm"))){usage(ch);return 1;}
        if(focus!=-1){
            send_to_char("Your full element is already chosen and cannot be changed here.\n\r",ch);
            return 1;
        }
        if(!*args[3]){
            snprintf(line,sizeof(line),"Permanent choice: %s cap8, others4. Free; no ranks "
                     "granted. Repeat with confirm to save.\n\r",names[selected-ELEM_FIRE]);
            send_to_char(line,ch);return 1;
        }
        request.action=HYBRID_LESSON_SPECIALIZE;request.value=selected;
    }else if(!strcmp(args[1],"attune")){
        if(*args[3]||(*args[2]&&strcmp(args[2],"confirm"))){usage(ch);return 1;}
        if(focus==-1){send_to_char("Choose and confirm a full element first.\n\r",ch);return 1;}
        if(choice){send_to_char("You are already attuned.\n\r",ch);return 1;}
        if(!*args[2]){
            snprintf(line,sizeof(line),"Permanent: %s rises to 10, its opposite falls to 3, "
                     "and element training ends. Repeat with confirm.\n\r",element_name(focus));
            send_to_char(line,ch);return 1;
        }
        request.action=HYBRID_LESSON_ELEMENT_FOCUS;request.value=focus;
    }else{
        if(selected<0||strcmp(args[2],"gain")||*args[3]){usage(ch);return 1;}
        if(focus==-1){send_to_char("Choose and confirm a full element before training.\n\r",ch);return 1;}
        request.action=HYBRID_LESSON_RANK;request.index=(size_t)selected;
    }
    result(ch,hybrid_training_commit(ch,&request));return 1;
}
