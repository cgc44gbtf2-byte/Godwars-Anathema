/* Powers restored by the class audit: Matter 1 Analyze, Dominate 5 Obedience
 * and Silver Fangs 5 Mastery, through the real command table. */
#define main aura_fixture_main
#include "test_hybrid_aura.c"
#undef main

static void gap_run(CHAR_DATA *ch, const char *line)
{
    char buf[MAX_INPUT_LENGTH];
    snprintf(buf, sizeof buf, "%s", line);
    ch->wait = 0;
    interpret(ch, buf);
}

static void clear_output(void)
{
    for (int n = 0; n < 3; n++) { descs[n].outtop = 0; outputs[n][0] = '\0'; }
}

static void analyze(void)
{
    fixture(CLASS_MAGE, 0, 0, -1, 0);
    relic.carried_by = &actors[0]; relic.wear_loc = WEAR_NONE; relic.next_content = NULL;
    actors[0].carrying = &relic;

    actors[0].spheres[MMAT] = 0;
    gap_run(&actors[0], "analyze relic");
    assert(strstr(outputs[0], "You need Matter 1"));

    clear_output(); actors[0].spheres[MMAT] = 1;
    gap_run(&actors[0], "analyze relic");
    assert(strstr(outputs[0], "Object 'relic' is type"));

    clear_output(); gap_run(&actors[0], "analyze");
    assert(strstr(outputs[0], "Analyze what?"));
    clear_output(); gap_run(&actors[0], "analyze nothing");
    assert(strstr(outputs[0], "You see nothing like that here."));

    /* An object lying in the room can be read too. */
    clear_output(); actors[0].carrying = NULL; relic.carried_by = NULL;
    relic.in_room = &room; room.contents = &relic;
    gap_run(&actors[0], "analyze relic");
    assert(strstr(outputs[0], "Object 'relic' is type"));
    room.contents = NULL; relic.in_room = NULL;

    /* Other classes get the ordinary unknown-command reply. */
    fixture(CLASS_WEREWOLF, 0, 0, -1, 0);
    do_analyze(&actors[0], "relic");
    assert(strstr(outputs[0], "Huh?"));
}

static void dominate_setup(long rank)
{
    fixture(CLASS_VAMPIRE, 0, 0, -1, 0);
    pcs[0].powers[DISC_DOMINATE] = rank;
    actors[1].class = CLASS_VAMPIRE; actors[1].vampgen = 10;
    for (int n = 0; n < 3; n++) { pcs[n].flag = FLAG_PK; actors[n].save_attempt_time = current_time; }
}

static void obedience(void)
{
    /* Below Dominate 5 the order is spoken aloud. */
    dominate_setup(4);
    gap_run(&actors[0], "command beta sit");
    assert(strstr(outputs[2], "wants to sit"));
    assert(actors[1].position == POS_SITTING);

    /* Dominate 5: no speech, the order is given by will alone. */
    dominate_setup(5);
    gap_run(&actors[0], "command beta sit");
    assert(strstr(outputs[0], "You silently bend beta's will to 'sit'."));
    assert(!strstr(outputs[2], "wants to") && !strstr(outputs[1], "wants to"));
    assert(actors[1].position == POS_SITTING);
}

static void mastery_setup(void)
{
    fixture(CLASS_WEREWOLF, 0, 0, -1, 0);
    pcs[0].tribes[TRIBE_SILVER_FANGS] = 5;
    actors[1].class = CLASS_WEREWOLF;
    pcs[0].rank = 5; pcs[1].rank = 1;
    for (int n = 0; n < 3; n++) { pcs[n].flag = FLAG_PK; actors[n].save_attempt_time = current_time; }
}

static void mastery(void)
{
    /* A permitted order is obeyed and leaves the target briefly resistant. */
    mastery_setup();
    gap_run(&actors[0], "mastery beta sit");
    assert(actors[1].position == POS_SITTING);
    assert(pcs[1].resist[WILL_DOMINATE] > 0 && actors[0].wait == 12);
    assert(strstr(outputs[1], "Alpha orders you to 'sit'."));

    /* ... and cannot be mastered again straight away. */
    clear_output(); gap_run(&actors[0], "mastery beta stand");
    assert(actors[1].position == POS_SITTING && strstr(outputs[0], "will not bow"));

    /* Only the allowlisted bodily actions can be ordered. */
    static const char *const refused[] =
    {
        "drop all", "give all alpha", "quit", "delete", "config +brief",
        "say hello", "kill alpha", "sleep", "wear all", "remove all", NULL
    };
    for (int n = 0; refused[n] != NULL; n++)
    {
        char line[MAX_INPUT_LENGTH];
        mastery_setup();
        snprintf(line, sizeof line, "mastery beta %s", refused[n]);
        gap_run(&actors[0], line);
        assert(strstr(outputs[0], "Mastery can only order"));
        assert(actors[0].wait == 0 && pcs[1].resist[WILL_DOMINATE] == 0);
        assert(actors[1].position == POS_STANDING);
    }

    /* Abbreviations resolve as the target would type them. */
    mastery_setup(); actors[1].position = POS_RESTING;
    gap_run(&actors[0], "mastery beta st");
    assert(actors[1].position == POS_STANDING);

    /* Each guard refuses without charging recovery. */
    for (int guard = 0; guard < 10; guard++)
    {
        mastery_setup();
        switch (guard)
        {
            case 0: pcs[0].tribes[TRIBE_SILVER_FANGS] = 4; break;
            case 1: pcs[1].rank = 5; break;                       /* equal rank   */
            case 2: actors[1].class = CLASS_VAMPIRE; break;       /* not Garou    */
            case 3: actors[1].desc = NULL; break;                 /* link-dead    */
            case 4: actors[1].position = POS_SLEEPING; break;
            case 5: actors[1].level = LEV_BUI; break;             /* staff        */
            case 6: pcs[1].flag = 0; break;                       /* not PK       */
            case 7: SET_BIT(room.room_flags, ROOM_SAFE); break;
            case 8: actors[0].position = POS_SLEEPING; break;      /* caster asleep */
            case 9: actors[0].class = CLASS_MAGE; break;
        }
        if (guard == 8) do_mastery(&actors[0], "beta sit");
        else gap_run(&actors[0], "mastery beta sit");
        assert(actors[1].position != POS_SITTING);
        assert(pcs[1].resist[WILL_DOMINATE] == 0);
        assert(actors[0].wait == 0);
        REMOVE_BIT(room.room_flags, ROOM_SAFE);
    }

    /* Willpower resistance spends willpower instead. */
    mastery_setup();
    SET_BIT(pcs[1].resist[0], RES_DOMINATE); pcs[1].willpower[0] = 50;
    gap_run(&actors[0], "mastery beta sit");
    assert(actors[1].position == POS_STANDING && pcs[1].willpower[0] == 40);

    /* Missing or overlong arguments are harmless. */
    mastery_setup();
    do_mastery(&actors[0], "");
    do_mastery(&actors[0], "beta");
    do_mastery(NULL, "beta sit");
    do_mastery(&actors[0], NULL);
    {
        char longline[MAX_INPUT_LENGTH + 20];
        memset(longline, 'n', sizeof longline - 1); longline[sizeof longline - 1] = '\0';
        do_mastery(&actors[0], longline);
    }
    assert(actors[1].position == POS_STANDING && actors[0].wait == 0);
}

/* Choosing a tribe gift makes the tribe the Werewolf's clan. */
static void tribe_clans(void)
{
    fixture(CLASS_WEREWOLF, 0, 0, -1, 0);
    actors[0].clan = str_dup("");
    pcs[0].tgift[0] = pcs[0].tgift[1] = pcs[0].tgift[2] = -1;
    gap_run(&actors[0], "tribegifts silver fangs");
    assert(pcs[0].tgift[2] == TRIBE_SILVER_FANGS && !strcmp(actors[0].clan, "Silver Fangs"));
    assert(strstr(outputs[0], "Silver Fangs are now your tribe and clan"));
    /* An existing clan is kept. */
    fixture(CLASS_WEREWOLF, 0, 0, -1, 0);
    actors[0].clan = str_dup("Pack of Ash");
    pcs[0].tgift[0] = pcs[0].tgift[1] = pcs[0].tgift[2] = -1;
    gap_run(&actors[0], "tribegifts uktena");
    assert(pcs[0].tgift[2] == TRIBE_UKTENA && !strcmp(actors[0].clan, "Pack of Ash"));
    assert(werewolf_tribe_lookup("glasswalkers") == TRIBE_GLASS_WALKERS);
    assert(werewolf_tribe_lookup("Get of") == TRIBE_GET_OF_FENRIS);
    assert(werewolf_tribe_lookup("xx") == -1 && werewolf_tribe_lookup(NULL) == -1);
    assert(vampire_clan_lookup("necromancy") == vampire_clan_by_name("Giovanni"));
    assert(vampire_clan_lookup("caitiff") == NULL);
}

int main(void)
{
    analyze();
    obedience();
    mastery();
    tribe_clans();
    puts("Class gaps: Analyze, Obedience and Mastery passed.");
    return 0;
}
