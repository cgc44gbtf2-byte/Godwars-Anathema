/* Secondary Dragon: colour, skills and age through the atomic lesson API only.
 * Paid in the secondary's own Dragon points (and quest points for later ages,
 * as natively); never writes the original's vampgen, dragskills or dragcol. */
#include <sys/types.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "../../merc.h"
#include "access.h"
#include "player.h"
#include "dragon_training.h"
#include "training.h"

static const struct { const char *name; long id; } colors[] = {
    {"bronze",201},{"red",202},{"blue",203},{"silver",204},{"gold",205},{"black",206}
};

/* Same skills, ages and DP as native dragonskill. */
static const struct { const char *name; long flag, age, cost; } skills[] = {
    {"fangs",DRAG_FANGS,AGE_VYOUNG,1000},{"nightsight",DRAG_NIGHT,AGE_VYOUNG,1000},
    {"claws",DRAG_CLAWS,AGE_YOUNG,2000},{"horns",DRAG_HORNS,AGE_YOUNG,2000},
    {"wings",DRAG_WINGS,AGE_JUVENILE,3000},{"breath",DRAG_BREATH,AGE_JUVENILE,3000},
    {"tail",DRAG_TAIL,AGE_YADULT,4000},{"truesight",DRAG_TRUESIGHT,AGE_ADULT,5000},
    {"dust",DRAG_DUST,AGE_MATURE,6000},{"magic",DRAG_MAGIC,AGE_OLD,7000},
    {"scry",DRAG_SCRY,AGE_OLD,7000},{"readaura",DRAG_READAURA,AGE_VOLD,8000},
    {"shield",DRAG_SHIELD,AGE_ANCIENT,9000}
};

static const char *const age_names[] = {"", "Ancient Wyrm", "Wyrm", "Ancient",
    "Very Old", "Old", "Mature Adult", "Adult", "Young Adult", "Juvenile",
    "Young", "Very Young", "Hatchling"};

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

static void usage(CHAR_DATA *ch)
{
    send_to_char("Use: selfbrid dragon\n\r"
        "Choose your colour once: selfbrid dragon color <bronze|red|blue|silver|gold|black> confirm\n\r"
        "Learn a skill: selfbrid dragon <skill> learn\n\r"
        "Grow one age: selfbrid dragon age learn\n\r"
        "Skills, ages and prices match native dragonskill, paid in your "
        "secondary Dragon points (and quest points for later ages). Dragon "
        "powers work once a colour is chosen.\n\r",ch);
}

static void result(CHAR_DATA *ch,enum hybrid_lesson_result r)
{
    switch(r){
    case HYBRID_LESSON_OK:
        send_to_char("Secondary Dragon lesson completed and saved.\n\r",ch);break;
    case HYBRID_LESSON_NO_FUNDS:
        send_to_char("Not enough secondary Dragon points (or quest points). "
                     "Nothing changed.\n\r",ch);break;
    case HYBRID_LESSON_AT_CAP:
        send_to_char("Already learned, or the highest age. Nothing changed.\n\r",ch);break;
    case HYBRID_LESSON_PREREQUISITE:
        send_to_char("You are not old enough for that skill. Nothing changed.\n\r",ch);break;
    case HYBRID_LESSON_CHOICE_REQUIRED:
        send_to_char("Choose your colour first. Nothing changed.\n\r",ch);break;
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
                     "out of combat, with valid training data. Nothing changed.\n\r",ch);break;
    }
}

int hybrid_dragon_training_command(CHAR_DATA *ch,const char *argument)
{
    char args[4][16],tail[16],line[200];
    const char *p=argument?argument:"";
    if(!word(&p,args[0])||strcmp(args[0],"dragon"))return 0;
    if(!ch||IS_NPC(ch)||!ch->pcdata)return 1;
    for(int i=1;i<4;i++)if(!word(&p,args[i])){usage(ch);return 1;}
    if(!word(&p,tail)||*tail){usage(ch);return 1;}
    if(ch->class==CLASS_DRAGON){
        send_to_char("Dragon is your original parent. Use the unchanged native "
                     "dragonskill command.\n\r",ch);
        return 1;
    }
    /* The colour is chosen before the record is live, so read it directly. */
    const HYBRID_STATE *s=&ch->pcdata->hybrid;
    if(ch->pcdata->hybrid_present!=1||!hybrid_player_save_valid(ch)||
       s->secondary_class!=CLASS_DRAGON){
        send_to_char("You do not have a valid secondary Dragon record. "
                     "No conversion or training was performed.\n\r",ch);return 1;
    }
    if(get_trust(ch)<LEV_AWA){
        send_to_char("Secondary Dragon training requires the same awakened-tier "
                     "access as native dragonskill.\n\r",ch);
        return 1;
    }
    HYBRID_LESSON_REQUEST request={0};
    request.parent=CLASS_DRAGON;
    if(!*args[1]){
        long age=s->secondary_generation;
        const char *color="not chosen";
        for(size_t i=0;i<sizeof(colors)/sizeof(colors[0]);++i)
            if(s->secondary_build==colors[i].id)color=colors[i].name;
        snprintf(line,sizeof(line),"Secondary Dragon: %s, %s; %ld Dragon points.\n\r",
                 color,age>=1&&age<=AGE_HATCHLING?age_names[age]:"unaged",
                 s->secondary_classpoints[CP_CURRENT]);
        send_to_char(line,ch);
        for(size_t i=0;i<sizeof(skills)/sizeof(skills[0]);++i){
            const int known=(s->secondary_progression.dragon_skills&skills[i].flag)!=0;
            snprintf(line,sizeof(line),"%-10s: %s; %ld DP, from %s.\n\r",skills[i].name,
                known?"learned":(age<=skills[i].age?"available":"too young"),
                skills[i].cost,age_names[skills[i].age]);
            send_to_char(line,ch);
        }
        usage(ch);return 1;
    }
    if(!strcmp(args[1],"color")||!strcmp(args[1],"colour")){
        long id=0;
        for(size_t i=0;i<sizeof(colors)/sizeof(colors[0]);++i)
            if(!strcmp(args[2],colors[i].name))id=colors[i].id;
        if(!id||(*args[3]&&strcmp(args[3],"confirm"))){usage(ch);return 1;}
        if(s->secondary_build){
            send_to_char("Your colour is already chosen and cannot be changed here.\n\r",ch);
            return 1;
        }
        if(!*args[3]){
            snprintf(line,sizeof(line),"Permanent, free choice: a %s dragon. Repeat with "
                     "confirm to save.\n\r",args[2]);
            send_to_char(line,ch);return 1;
        }
        request.action=HYBRID_LESSON_BUILD;request.value=id;
    }else if(!strcmp(args[1],"age")){
        if(strcmp(args[2],"learn")||*args[3]){usage(ch);return 1;}
        request.action=HYBRID_LESSON_DRAGON_AGE;
    }else{
        long flag=0;
        for(size_t i=0;i<sizeof(skills)/sizeof(skills[0]);++i)
            if(!strcmp(args[1],skills[i].name))flag=skills[i].flag;
        if(!flag||strcmp(args[2],"learn")||*args[3]){usage(ch);return 1;}
        request.action=HYBRID_LESSON_DRAGON_SKILL;request.index=(size_t)flag;
    }
    result(ch,hybrid_training_commit(ch,&request));return 1;
}
