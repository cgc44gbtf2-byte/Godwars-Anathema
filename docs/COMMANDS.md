# Command reference

Generated from the command table (`interp.c`) and the group table (`command_groups.c`).
In the game, `commands` shows the same groups, `commands <group>` shows one, and `wizhelp` lists staff groups.
The table order in `interp.c` decides which command an abbreviation runs, so it is not sorted. The groups below are only for display.

Help column: the help file that answers `help <command>`. Hybrid topics come from `classes/hybrid/help.c`. Hidden commands are aliases, internal hooks or socials that are not listed.

## Staff command changes

- Commands that change or remove another player now need a higher rank than the target: `mset`, `pset`, `setdisc`, `setsphere`, `setclandisc`, `setclansphere`, `setgift`, `generation`, `cdest`, `mclear`, `wizdox`, `log`, `transfer` and `nuke`. Mobiles and yourself are always allowed. `clearclass` keeps its original rule (any implementor can use it on anyone).
- `nuke` needs the exact full character name and the word `confirm`, and never works on yourself.
- `randomload` gives up after 100,000 tries instead of looping forever when no room fits.
- `pset <player> gen` now updates the generation-dependent stats as well.
- `oclone` copies the object's own prototype. `vopen` reports free vnum ranges correctly. Negative vnums are rejected by the room, object and mobile lookups.
- Removed: `blah` (a joke command) and `familiar` (it had no working code).
- `commands` and `wizhelp` list commands by group. The old `commands` showed nothing for most players, because it only listed level-0 commands.
- The `mana` spell is now item-only (level 99). It could be cast for free and refilled mana without limit.

## Help files

Help loads from `main.hlp`, `class.hlp`, `clan.hlp`, `immref.hlp`, `olc.hlp` and `commands.hlp`, in that order (`area.lst`, also written by `asave list`). `help <word>` tries an exact keyword first, then the first keyword that starts with the word. Hybrid topics (`help hybrid`, `help selfbrid`, `help <hybrid name>`) are answered by `classes/hybrid/help.c` when no file entry matches.

- `commands.hlp` holds one entry per player command that had no help: syntax, what it does, and the class and rank it needs.
- Staff commands are documented in `immref.hlp` and building commands in `olc.hlp`, at the command's own level.
- `help index` lists the topic groups.
- `tests/test_help_coverage.py` checks that every listed command has help and that no help keyword hides a hybrid topic.

## Groups

| Group | Commands |
|---|---|
| Movement | 23 |
| Information | 33 |
| Communication | 30 |
| Objects | 39 |
| Combat | 18 |
| Character | 16 |
| Group and social | 9 |
| Configuration | 14 |
| Account | 5 |
| Clan | 12 |
| Hybrid | 1 |
| Shared senses | 9 |
| Vampire | 93 |
| Werewolf | 68 |
| Mage | 31 |
| Sorcerer | 11 |
| Highlander | 8 |
| Drow | 13 |
| Ninja | 13 |
| Dragon | 6 |
| Monk | 13 |
| Elementalist | 29 |
| Building | 14 |
| Staff | 84 |
| Hidden | 7 |
| Fae | 10 |

## Movement

| Command | Level | Help |
|---|---|---|
| `/` | Mortal | main.hlp |
| `chome` | Mortal | commands.hlp |
| `crecall` | Mortal | commands.hlp |
| `down` | Mortal | main.hlp |
| `east` | Mortal | main.hlp |
| `enter` | Mortal | commands.hlp |
| `escape` | Mortal | main.hlp |
| `home` | Mortal | main.hlp |
| `meditate` | Mortal | commands.hlp |
| `move` | Mortal | commands.hlp |
| `north` | Mortal | main.hlp |
| `recall` | Mortal | main.hlp |
| `rest` | Mortal | main.hlp |
| `sit` | Mortal | commands.hlp |
| `sleep` | Mortal | main.hlp |
| `south` | Mortal | main.hlp |
| `stand` | Mortal | main.hlp |
| `step` | Avatar | commands.hlp |
| `travel` | Avatar | commands.hlp |
| `umbra` | Avatar | commands.hlp |
| `up` | Mortal | main.hlp |
| `wake` | Mortal | main.hlp |
| `west` | Mortal | main.hlp |

## Information

| Command | Level | Help |
|---|---|---|
| `affects` | Mortal | commands.hlp |
| `afk` | Mortal | commands.hlp |
| `areas` | Mortal | main.hlp |
| `commands` | Mortal | main.hlp |
| `compare` | Mortal | commands.hlp |
| `consider` | Mortal | main.hlp |
| `credits` | Mortal | main.hlp |
| `equipment` | Mortal | main.hlp |
| `examine` | Mortal | main.hlp |
| `exits` | Mortal | main.hlp |
| `exp` | Mortal | commands.hlp |
| `finger` | Mortal | commands.hlp |
| `heal` | Mortal | commands.hlp |
| `help` | Mortal | commands.hlp |
| `leaderboard` | Mortal | commands.hlp |
| `level` | Mortal | commands.hlp |
| `locate` | Mortal | main.hlp |
| `look` | Mortal | main.hlp |
| `map` | Mortal | commands.hlp |
| `peek` | Mortal | commands.hlp |
| `report` | Mortal | main.hlp |
| `safe` | Mortal | commands.hlp |
| `scan` | Mortal | main.hlp |
| `score` | Mortal | main.hlp |
| `skill` | Mortal | main.hlp |
| `socials` | Mortal | main.hlp |
| `spells` | Mortal | commands.hlp |
| `time` | Mortal | main.hlp |
| `totalscore` | Mortal | commands.hlp |
| `weather` | Mortal | main.hlp |
| `where` | Mortal | main.hlp |
| `who` | Mortal | main.hlp |
| `wizlist` | Mortal | main.hlp |

## Communication

| Command | Level | Help |
|---|---|---|
| `'` | Mortal | — |
| `.` | Mortal | main.hlp |
| `;` | Mortal | main.hlp |
| `>` | Avatar | commands.hlp |
| `board` | Mortal | main.hlp |
| `chat` | Mortal | main.hlp |
| `email` | Mortal | commands.hlp |
| `gtell` | Mortal | main.hlp |
| `hightalk` | Mortal | commands.hlp |
| `howl` | Mortal | commands.hlp |
| `magetalk` | Mortal | commands.hlp |
| `mikt` | Mortal | commands.hlp |
| `monk` | Mortal | commands.hlp |
| `music` | Mortal | main.hlp |
| `newbie` | Mortal | main.hlp |
| `note` | Mortal | main.hlp |
| `ooc` | Mortal | commands.hlp |
| `pose` | Mortal | main.hlp |
| `quest` | Mortal | main.hlp |
| `reply` | Mortal | main.hlp |
| `say` | Mortal | main.hlp |
| `shout` | Mortal | main.hlp |
| `sign` | Avatar | commands.hlp |
| `sorctalk` | Avatar | commands.hlp |
| `telepathy` | Mortal | commands.hlp |
| `tell` | Mortal | main.hlp |
| `vamptalk` | Avatar | commands.hlp |
| `vtalk` | Avatar | commands.hlp |
| `whisper` | Mortal | commands.hlp |
| `yell` | Mortal | main.hlp |

## Objects

| Command | Level | Help |
|---|---|---|
| `activate` | Mortal | commands.hlp |
| `artifact` | Mortal | commands.hlp |
| `brandish` | Mortal | commands.hlp |
| `buy` | Mortal | commands.hlp |
| `call` | Mortal | main.hlp |
| `claim` | Mortal | main.hlp |
| `close` | Mortal | main.hlp |
| `complete` | Mortal | main.hlp |
| `drop` | Mortal | main.hlp |
| `eat` | Mortal | commands.hlp |
| `get` | Mortal | main.hlp |
| `gift` | Mortal | main.hlp |
| `give` | Mortal | main.hlp |
| `hold` | Mortal | main.hlp |
| `inventory` | Mortal | main.hlp |
| `list` | Mortal | commands.hlp |
| `lock` | Mortal | main.hlp |
| `open` | Mortal | main.hlp |
| `pick` | Mortal | main.hlp |
| `pour` | Mortal | commands.hlp |
| `press` | Mortal | commands.hlp |
| `pull` | Mortal | commands.hlp |
| `put` | Mortal | main.hlp |
| `quaff` | Mortal | commands.hlp |
| `read` | Mortal | commands.hlp |
| `recharge` | Mortal | main.hlp |
| `recite` | Mortal | commands.hlp |
| `remove` | Mortal | main.hlp |
| `sacrifice` | Mortal | main.hlp |
| `sell` | Mortal | commands.hlp |
| `take` | Mortal | main.hlp |
| `token` | Mortal | main.hlp |
| `turn` | Mortal | commands.hlp |
| `twist` | Mortal | commands.hlp |
| `unlock` | Mortal | main.hlp |
| `value` | Mortal | commands.hlp |
| `wear` | Mortal | main.hlp |
| `wield` | Mortal | main.hlp |
| `zap` | Mortal | commands.hlp |

## Combat

| Command | Level | Help |
|---|---|---|
| `autostance` | Mortal | main.hlp |
| `berserk` | Mortal | main.hlp |
| `cast` | Mortal | main.hlp |
| `decapitate` | Avatar | main.hlp |
| `destroy` | Avatar | commands.hlp |
| `disarm` | Mortal | main.hlp |
| `flee` | Mortal | main.hlp |
| `flex` | Avatar | commands.hlp |
| `grip` | Mortal | commands.hlp |
| `hurl` | Mortal | main.hlp |
| `kick` | Mortal | main.hlp |
| `kill` | Mortal | main.hlp |
| `pkme` | Avatar | main.hlp |
| `punch` | Mortal | main.hlp |
| `redirect` | Mortal | commands.hlp |
| `rescue` | Mortal | main.hlp |
| `smother` | Mortal | main.hlp |
| `stance` | Mortal | commands.hlp |

## Character

| Command | Level | Help |
|---|---|---|
| `autoclass` | Avatar | commands.hlp |
| `blindfold` | Mortal | main.hlp |
| `defences` | Avatar | commands.hlp |
| `gag` | Mortal | main.hlp |
| `roleplay` | Avatar | commands.hlp |
| `sneak` | Mortal | main.hlp |
| `summon` | Mortal | commands.hlp |
| `tie` | Mortal | main.hlp |
| `train` | Mortal | main.hlp |
| `transport` | Mortal | commands.hlp |
| `unpolymorph` | Sorcerer | commands.hlp |
| `untie` | Mortal | main.hlp |
| `upkeep` | Avatar | commands.hlp |
| `vampire` | Avatar | commands.hlp |
| `visible` | Mortal | main.hlp |
| `willpower` | Mortal | commands.hlp |

## Group and social

| Command | Level | Help |
|---|---|---|
| `[` | Avatar | commands.hlp |
| `accept` | Mortal | commands.hlp |
| `breakup` | Mortal | commands.hlp |
| `covenant` | Avatar | commands.hlp |
| `cvalk` | Avatar | commands.hlp |
| `follow` | Mortal | main.hlp |
| `group` | Mortal | main.hlp |
| `order` | Mortal | main.hlp |
| `propose` | Mortal | commands.hlp |

## Configuration

| Command | Level | Help |
|---|---|---|
| `ansi` | Mortal | main.hlp |
| `autoexit` | Mortal | commands.hlp |
| `automap` | Mortal | commands.hlp |
| `autofollow` | Mortal | commands.hlp |
| `autosearch` | Mortal | commands.hlp |
| `blank` | Mortal | commands.hlp |
| `brief` | Mortal | commands.hlp |
| `channels` | Mortal | main.hlp |
| `config` | Mortal | main.hlp |
| `cprompt` | Mortal | main.hlp |
| `description` | Mortal | main.hlp |
| `prompt` | Mortal | main.hlp |
| `showdamage` | Mortal | commands.hlp |
| `title` | Mortal | main.hlp |

## Account

| Command | Level | Help |
|---|---|---|
| `authorize` | Mortal | commands.hlp |
| `delete` | Mortal | commands.hlp |
| `password` | Mortal | main.hlp |
| `quit` | Mortal | main.hlp |
| `save` | Mortal | main.hlp |

## Clan

| Command | Level | Help |
|---|---|---|
| `clan` | Avatar | class.hlp |
| `decide` | Avatar | commands.hlp |
| `demote` | Mortal | commands.hlp |
| `expel` | Avatar | commands.hlp |
| `failure` | Mortal | commands.hlp |
| `favour` | Avatar | commands.hlp |
| `humble` | Avatar | commands.hlp |
| `invite` | Avatar | commands.hlp |
| `mclan` | Avatar | commands.hlp |
| `outcast` | Mortal | commands.hlp |
| `promote` | Mortal | commands.hlp |
| `promotion` | Mortal | commands.hlp |

## Hybrid

| Command | Level | Help |
|---|---|---|
| `selfbrid` | Avatar | hybrid help |

## Shared senses

| Command | Level | Help |
|---|---|---|
| `claws` | Avatar | commands.hlp |
| `fangs` | Avatar | commands.hlp |
| `heighten` | Avatar | commands.hlp |
| `mindblock` | Avatar | commands.hlp |
| `nightsight` | Avatar | commands.hlp |
| `readaura` | Avatar | commands.hlp |
| `scry` | Avatar | commands.hlp |
| `shield` | Avatar | commands.hlp |
| `web` | Avatar | commands.hlp |

## Vampire

| Command | Level | Help |
|---|---|---|
| `armsabyss` | Avatar | commands.hlp |
| `awe` | Avatar | commands.hlp |
| `beastform` | Mortal | commands.hlp |
| `beastwithin` | Avatar | commands.hlp |
| `beckoning` | Avatar | commands.hlp |
| `bloodagony` | Avatar | commands.hlp |
| `bloodpotency` | Avatar | commands.hlp |
| `bloodrage` | Avatar | commands.hlp |
| `bonecraft` | Avatar | commands.hlp |
| `cauldronblood` | Avatar | commands.hlp |
| `cauldronofblood` | Avatar | commands.hlp |
| `celerity` | Avatar | class.hlp |
| `change` | Avatar | commands.hlp |
| `chiroptean` | Avatar | commands.hlp |
| `clandisc` | Avatar | class.hlp |
| `cloneobject` | Avatar | commands.hlp |
| `command` | Avatar | commands.hlp |
| `conditioning` | Avatar | commands.hlp |
| `controlbeast` | Avatar | commands.hlp |
| `controlillusion` | Avatar | commands.hlp |
| `discipline` | Avatar | commands.hlp |
| `disintegrate` | Mortal | commands.hlp |
| `dreadgaze` | Avatar | commands.hlp |
| `earthmeld` | Avatar | commands.hlp |
| `earthshift` | Mortal | commands.hlp |
| `embrace` | Avatar | commands.hlp |
| `empathy` | Mortal | commands.hlp |
| `enrage` | Avatar | commands.hlp |
| `entrancement` | Avatar | commands.hlp |
| `eshift` | Mortal | commands.hlp |
| `eyesoftheserpent` | Mortal | commands.hlp |
| `falseappearance` | Avatar | commands.hlp |
| `feed` | Avatar | commands.hlp |
| `fist` | Avatar | commands.hlp |
| `fleshbond` | Avatar | commands.hlp |
| `fleshcraft` | Avatar | commands.hlp |
| `formillusion` | Avatar | commands.hlp |
| `frenzytrigger` | Avatar | commands.hlp |
| `horrid` | Mortal | commands.hlp |
| `infirmity` | Avatar | commands.hlp |
| `lamprey` | Avatar | commands.hlp |
| `leech` | Avatar | commands.hlp |
| `majesty` | Avatar | commands.hlp |
| `malleable` | Avatar | commands.hlp |
| `mark` | Mortal | commands.hlp |
| `mask` | Avatar | commands.hlp |
| `mindblast` | Avatar | commands.hlp |
| `mirrorimage` | Avatar | commands.hlp |
| `mummify` | Avatar | commands.hlp |
| `omnipotence` | Avatar | commands.hlp |
| `pigeon` | Avatar | commands.hlp |
| `plasmaform` | Avatar | commands.hlp |
| `possession` | Avatar | commands.hlp |
| `potency` | Avatar | commands.hlp |
| `powers` | Avatar | commands.hlp |
| `preserve` | Avatar | commands.hlp |
| `regenerate` | Avatar | commands.hlp |
| `sbreath` | Avatar | commands.hlp |
| `serenity` | Avatar | commands.hlp |
| `serpent` | Avatar | commands.hlp |
| `shadowbody` | Avatar | commands.hlp |
| `shadowforge` | Mortal | commands.hlp |
| `shadowstep` | Avatar | commands.hlp |
| `shroudnight` | Avatar | commands.hlp |
| `silencedeath` | Avatar | commands.hlp |
| `silenceofdeath` | Avatar | commands.hlp |
| `songserenity` | Avatar | commands.hlp |
| `soulmask` | Avatar | commands.hlp |
| `spiriteyes` | Avatar | commands.hlp |
| `spiritform` | Avatar | commands.hlp |
| `spiritgate` | Avatar | commands.hlp |
| `spiritguardian` | Avatar | commands.hlp |
| `spit` | Avatar | commands.hlp |
| `succulence` | Avatar | commands.hlp |
| `summoning` | Avatar | commands.hlp |
| `tasteblood` | Avatar | commands.hlp |
| `tastedeath` | Avatar | commands.hlp |
| `tasteofblood` | Avatar | commands.hlp |
| `teachdisc` | Avatar | class.hlp |
| `tenebrous` | Mortal | commands.hlp |
| `thanatopsis` | Avatar | commands.hlp |
| `theftofvitae` | Avatar | commands.hlp |
| `theftvitae` | Avatar | commands.hlp |
| `thinblood` | Mortal | commands.hlp |
| `tongue` | Avatar | commands.hlp |
| `torment` | Mortal | commands.hlp |
| `truedisguise` | Avatar | commands.hlp |
| `unveil` | Avatar | commands.hlp |
| `vanish` | Avatar | commands.hlp |
| `varmor` | Avatar | commands.hlp |
| `weakness` | Avatar | commands.hlp |
| `zombie` | Avatar | commands.hlp |
| `zuloform` | Avatar | commands.hlp |

## Werewolf

| Command | Level | Help |
|---|---|---|
| `advance` | Avatar | commands.hlp |
| `aeolus` | Avatar | commands.hlp |
| `balorsgaze` | Avatar | commands.hlp |
| `beastlife` | Avatar | commands.hlp |
| `blissful` | Avatar | commands.hlp |
| `bloodyfeast` | Avatar | commands.hlp |
| `blur` | Avatar | commands.hlp |
| `bodywrack` | Avatar | commands.hlp |
| `breathwyld` | Avatar | commands.hlp |
| `bridgewalk` | Avatar | commands.hlp |
| `burrow` | Avatar | commands.hlp |
| `calm` | Avatar | commands.hlp |
| `camouflage` | Avatar | commands.hlp |
| `clapthunder` | Avatar | commands.hlp |
| `cutting` | Avatar | commands.hlp |
| `dazzle` | Avatar | commands.hlp |
| `diagnostics` | Avatar | commands.hlp |
| `disquiet` | Avatar | commands.hlp |
| `dominator` | Avatar | commands.hlp |
| `doppleganger` | Avatar | commands.hlp |
| `elemental` | Avatar | commands.hlp |
| `faeriekin` | Avatar | commands.hlp |
| `faerielight` | Avatar | commands.hlp |
| `falling` | Avatar | commands.hlp |
| `fetishdoll` | Avatar | commands.hlp |
| `fog` | Avatar | commands.hlp |
| `friend` | Avatar | commands.hlp |
| `geas` | Avatar | commands.hlp |
| `gifts` | Avatar | commands.hlp |
| `grasp` | Avatar | commands.hlp |
| `halosun` | Avatar | commands.hlp |
| `helios` | Avatar | commands.hlp |
| `howlbanshee` | Avatar | commands.hlp |
| `infest` | Avatar | commands.hlp |
| `invisibility` | Avatar | commands.hlp |
| `invoke` | Avatar | commands.hlp |
| `jamtech` | Avatar | commands.hlp |
| `lobotomy` | Avatar | commands.hlp |
| `lycaon` | Avatar | commands.hlp |
| `mother` | Avatar | commands.hlp |
| `obedience` | Avatar | commands.hlp |
| `mastery` | Avatar | commands.hlp |
| `paralyzingstare` | Avatar | commands.hlp |
| `persuasion` | Avatar | commands.hlp |
| `porcupine` | Avatar | commands.hlp |
| `primalanger` | Avatar | commands.hlp |
| `pulse` | Avatar | commands.hlp |
| `quicksand` | Avatar | commands.hlp |
| `rage` | Avatar | commands.hlp |
| `reach` | Avatar | commands.hlp |
| `reshapeobject` | Avatar | commands.hlp |
| `screamgaia` | Avatar | commands.hlp |
| `shift` | Avatar | class.hlp |
| `songofrage` | Avatar | commands.hlp |
| `spiritward` | Avatar | commands.hlp |
| `summonnetspider` | Avatar | commands.hlp |
| `surge` | Avatar | commands.hlp |
| `totemgift` | Avatar | commands.hlp |
| `tribegifts` | Avatar | commands.hlp |
| `umbralvision` | Avatar | commands.hlp |
| `wallgranite` | Avatar | commands.hlp |
| `whelp` | Avatar | commands.hlp |
| `wrath` | Avatar | commands.hlp |
| `wwarmor` | Avatar | commands.hlp |
| `wwgifts` | Avatar | commands.hlp |
| `wwpowers` | Avatar | commands.hlp |
| `wyld` | Avatar | commands.hlp |
| `wyrmcall` | Avatar | commands.hlp |

## Mage

| Command | Level | Help |
|---|---|---|
| `alterweight` | Avatar | commands.hlp |
| `analyze` | Avatar | commands.hlp |
| `arete` | Avatar | commands.hlp |
| `beginnersluck` | Avatar | commands.hlp |
| `betterbody` | Avatar | commands.hlp |
| `breakdreamshell` | Avatar | commands.hlp |
| `brittlebones` | Avatar | commands.hlp |
| `clansphere` | Avatar | commands.hlp |
| `contingency` | Avatar | commands.hlp |
| `doublecast` | Avatar | commands.hlp |
| `electricalchaos` | Avatar | commands.hlp |
| `friction` | Avatar | commands.hlp |
| `heartsblood` | Avatar | commands.hlp |
| `holysmote` | Avatar | commands.hlp |
| `inferno` | Avatar | commands.hlp |
| `lifescan` | Avatar | commands.hlp |
| `magearmor` | Avatar | commands.hlp |
| `mageenchant` | Avatar | commands.hlp |
| `mageheal` | Avatar | commands.hlp |
| `mageinvis` | Avatar | commands.hlp |
| `mutateephemera` | Avatar | commands.hlp |
| `polymorphother` | Avatar | commands.hlp |
| `rift` | Avatar | commands.hlp |
| `sculpture` | Avatar | commands.hlp |
| `selectspheres` | Avatar | commands.hlp |
| `shatterwall` | Avatar | commands.hlp |
| `sphere` | Avatar | commands.hlp |
| `spiritcaress` | Avatar | commands.hlp |
| `spiritsense` | Avatar | commands.hlp |
| `stepsideways` | Avatar | commands.hlp |
| `ward` | Avatar | commands.hlp |

## Sorcerer

| Command | Level | Help |
|---|---|---|
| `apprentice` | Sorcerer | class.hlp |
| `chant` | Sorcerer | commands.hlp |
| `clearstats` | Mortal | commands.hlp |
| `colors` | Sorcerer | commands.hlp |
| `enchant` | Sorcerer | commands.hlp |
| `honor` | Mortal | commands.hlp |
| `learn` | Sorcerer | class.hlp |
| `recipe` | Sorcerer | class.hlp |
| `sorccreate` | Sorcerer | commands.hlp |
| `vision` | Sorcerer | commands.hlp |
| `write` | Mortal | commands.hlp |

## Highlander

| Command | Level | Help |
|---|---|---|
| `bash` | Mortal | commands.hlp |
| `bflash` | Mortal | commands.hlp |
| `counter` | Mortal | class.hlp |
| `forge` | Mortal | commands.hlp |
| `htwist` | Mortal | commands.hlp |
| `increase` | Mortal | commands.hlp |
| `judge` | Mortal | commands.hlp |
| `lunge` | Mortal | commands.hlp |

## Drow

| Command | Level | Help |
|---|---|---|
| `acidbolt` | Avatar | commands.hlp |
| `attunement` | Avatar | commands.hlp |
| `darkvision` | Avatar | commands.hlp |
| `dimensiondoor` | Avatar | commands.hlp |
| `dinduct` | Avatar | commands.hlp |
| `drowarmor` | Avatar | commands.hlp |
| `drowupkeep` | Avatar | commands.hlp |
| `faeriefire` | Avatar | commands.hlp |
| `globedarkness` | Avatar | commands.hlp |
| `prayer` | Avatar | class.hlp |
| `shoot` | Avatar | commands.hlp |
| `skipdisc` | Avatar | commands.hlp |
| `summonspider` | Avatar | commands.hlp |

## Ninja

| Command | Level | Help |
|---|---|---|
| `bomuzite` | Avatar | commands.hlp |
| `hakunetsu` | Avatar | commands.hlp |
| `harakiri` | Avatar | commands.hlp |
| `kakusu` | Avatar | commands.hlp |
| `michi` | Avatar | commands.hlp |
| `mienaku` | Avatar | commands.hlp |
| `mizotamouyo` | Avatar | commands.hlp |
| `ninjaarmor` | Avatar | commands.hlp |
| `orimasu` | Avatar | commands.hlp |
| `principle` | Avatar | commands.hlp |
| `shuurai` | Avatar | commands.hlp |
| `tsumazuku` | Avatar | commands.hlp |
| `tsume` | Avatar | commands.hlp |

## Dragon

| Command | Level | Help |
|---|---|---|
| `breath` | Avatar | commands.hlp |
| `dragonskill` | Mortal | commands.hlp |
| `dust` | Mortal | commands.hlp |
| `horns` | Mortal | commands.hlp |
| `morph` | Mortal | commands.hlp |
| `stail` | Mortal | commands.hlp |

## Monk

| Command | Level | Help |
|---|---|---|
| `almighty` | Avatar | commands.hlp |
| `aurashot` | Avatar | commands.hlp |
| `blitz` | Avatar | commands.hlp |
| `celestial` | Avatar | commands.hlp |
| `chimera` | Avatar | commands.hlp |
| `cripple` | Avatar | commands.hlp |
| `darkblaze` | Avatar | commands.hlp |
| `lifecloak` | Avatar | commands.hlp |
| `monkarmor` | Avatar | commands.hlp |
| `monklearn` | Avatar | class.hlp |
| `repeat` | Avatar | commands.hlp |
| `stunfist` | Avatar | commands.hlp |
| `touch` | Avatar | commands.hlp |

## Elementalist

| Command | Level | Help |
|---|---|---|
| `aquabarrier` | Avatar | commands.hlp |
| `atoningwinds` | Avatar | commands.hlp |
| `cloakofsight` | Avatar | commands.hlp |
| `elemarmor` | Avatar | commands.hlp |
| `elemskill` | Avatar | commands.hlp |
| `farsight` | Avatar | commands.hlp |
| `fireblade` | Avatar | commands.hlp |
| `flarearrow` | Avatar | commands.hlp |
| `holyaura` | Avatar | commands.hlp |
| `iciclestorm` | Avatar | commands.hlp |
| `infinitesight` | Avatar | commands.hlp |
| `liquifyearth` | Avatar | commands.hlp |
| `localquake` | Avatar | commands.hlp |
| `mirageslice` | Avatar | commands.hlp |
| `nightblade` | Avatar | commands.hlp |
| `phoenixform` | Avatar | commands.hlp |
| `slow` | Avatar | commands.hlp |
| `solarflash` | Avatar | commands.hlp |
| `solarlight` | Avatar | commands.hlp |
| `spiralmoon` | Avatar | commands.hlp |
| `spiritspeak` | Avatar | commands.hlp |
| `stoneblast` | Avatar | commands.hlp |
| `stoneform` | Avatar | commands.hlp |
| `sunbath` | Avatar | commands.hlp |
| `ultimawave` | Avatar | commands.hlp |
| `watercontrol` | Avatar | commands.hlp |
| `watertravel` | Avatar | commands.hlp |
| `windblades` | Avatar | commands.hlp |
| `windwings` | Avatar | commands.hlp |

## Fae

| Command | Level | Help |
|---|---|---|
| `bloodpact` | Avatar | commands.hlp |
| `earthshield` | Avatar | commands.hlp |
| `faeequipment` | Avatar | commands.hlp |
| `faepower` | Avatar | commands.hlp |
| `faestorm` | Avatar | commands.hlp |
| `soar` | Avatar | commands.hlp |
| `trueform` | Avatar | commands.hlp |
| `wail` | Avatar | commands.hlp |
| `windwhisper` | Avatar | commands.hlp |
| `wingslice` | Avatar | commands.hlp |

## Building

| Command | Level | Help |
|---|---|---|
| `aedit` | Implementor | olc.hlp |
| `alist` | Builder | olc.hlp |
| `asave` | Builder | olc.hlp |
| `ashow` | Builder | olc.hlp |
| `exlist` | Implementor | olc.hlp |
| `medit` | Builder | olc.hlp |
| `mshow` | Builder | olc.hlp |
| `oedit` | Builder | olc.hlp |
| `oshow` | Builder | olc.hlp |
| `redit` | Builder | olc.hlp |
| `resets` | Builder | olc.hlp |
| `rshow` | Builder | olc.hlp |
| `vlist` | Implementor | immref.hlp |
| `vopen` | Implementor | immref.hlp |

## Staff

| Command | Level | Help |
|---|---|---|
| `allow` | Implementor | immref.hlp |
| `anull` | Implementor | immref.hlp |
| `at` | Immortal | immref.hlp |
| `bamfin` | Builder | immref.hlp |
| `bamfout` | Builder | immref.hlp |
| `ban` | Implementor | immref.hlp |
| `cdest` | Implementor | immref.hlp |
| `clanadmin` | Immortal | immref.hlp |
| `clanname` | Immortal | immref.hlp |
| `clearclass` | Implementor | immref.hlp |
| `clearreply` | Immortal | immref.hlp |
| `copyover` | Implementor | immref.hlp |
| `delevel` | Implementor | immref.hlp |
| `deny` | Immortal | immref.hlp |
| `disable` | Implementor | immref.hlp |
| `disconnect` | Immortal | immref.hlp |
| `divorce` | Immortal | immref.hlp |
| `echo` | Immortal | immref.hlp |
| `expmod` | Immortal | main.hlp |
| `force` | Immortal | immref.hlp |
| `freeze` | Immortal | immref.hlp |
| `generation` | Immortal | immref.hlp |
| `godstrike` | Implementor | immref.hlp |
| `goto` | Builder | immref.hlp |
| `immtalk` | Immortal | immref.hlp |
| `incog` | Immortal | immref.hlp |
| `invis` | Immortal | immref.hlp |
| `leaderclear` | Immortal | immref.hlp |
| `log` | Immortal | immref.hlp |
| `marry` | Immortal | immref.hlp |
| `mclear` | Immortal | immref.hlp |
| `memory` | Immortal | immref.hlp |
| `mfind` | Builder | immref.hlp |
| `mload` | Builder | immref.hlp |
| `mset` | Immortal | immref.hlp |
| `mstat` | Builder | immref.hlp |
| `mwhere` | Immortal | immref.hlp |
| `newbielock` | Immortal | immref.hlp |
| `notell` | Immortal | immref.hlp |
| `nuke` | Storyteller | immref.hlp |
| `oclone` | Implementor | immref.hlp |
| `ofind` | Builder | immref.hlp |
| `oload` | Builder | immref.hlp |
| `oreturn` | Immortal | immref.hlp |
| `oset` | Immortal | immref.hlp |
| `ostat` | Builder | immref.hlp |
| `oswitch` | Immortal | immref.hlp |
| `otransfer` | Immortal | immref.hlp |
| `paradox` | Immortal | main.hlp |
| `peace` | Immortal | immref.hlp |
| `pload` | Implementor | immref.hlp |
| `prepfor` | Implementor | immref.hlp |
| `pset` | Immortal | immref.hlp |
| `purge` | Builder | immref.hlp |
| `qmake` | Immortal | immref.hlp |
| `qset` | Immortal | immref.hlp |
| `qstat` | Immortal | immref.hlp |
| `randomload` | Immortal | immref.hlp |
| `recho` | Immortal | immref.hlp |
| `release` | Immortal | immref.hlp |
| `rename` | Immortal | immref.hlp |
| `restore` | Immortal | immref.hlp |
| `return` | Immortal | immref.hlp |
| `rset` | Immortal | immref.hlp |
| `setclandisc` | Immortal | immref.hlp |
| `setclansphere` | Immortal | immref.hlp |
| `setdisc` | Immortal | immref.hlp |
| `setflag` | Immortal | immref.hlp |
| `setgift` | Immortal | immref.hlp |
| `setsphere` | Immortal | immref.hlp |
| `shutdown` | Implementor | immref.hlp |
| `silence` | Immortal | immref.hlp |
| `slay` | Implementor | immref.hlp |
| `slookup` | Immortal | immref.hlp |
| `snoop` | Immortal | immref.hlp |
| `statcheck` | Immortal | immref.hlp |
| `superat` | Storyteller | immref.hlp |
| `switch` | Immortal | immref.hlp |
| `tick` | Builder | main.hlp |
| `transfer` | Builder | immref.hlp |
| `users` | Immortal | immref.hlp |
| `wizhelp` | Builder | immref.hlp |
| `wizlock` | Implementor | immref.hlp |
| `worldaff` | Immortal | immref.hlp |

## Hidden

| Command | Level | Help |
|---|---|---|
| `accep` | Mortal | — |
| `breaku` | Mortal | — |
| `clearclas` | Implementor | — |
| `propos` | Mortal | — |
| `qui` | Mortal | — |
| `shutdow` | Implementor | — |
| `sla` | Implementor | — |
