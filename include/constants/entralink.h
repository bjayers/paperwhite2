#ifndef POKEBW2_CONSTANTS_ENTRALINK_H
#define POKEBW2_CONSTANTS_ENTRALINK_H

// Paper White 2: the Entralink roguelike's fixed sizes, here so that the packers (datajson.constants()) and the editor
// read the same numbers as the game: the save's tables (include/paperwhite2/entralink_progress.h) and the Entree's
// lists (src/paperwhite2/ov143/paperwhite2_entree_lists.c). tools/paperwhite2/entralink_run.py, entralink_records.py
// and entralink_buffs.py refuse data past them, and the Entree Editor shows each count against its limit

// The bits of each kind, which the room format's progress ids index
#define ENTRALINK_PROGRESS_BATTLES_MAX 1024
#define ENTRALINK_PROGRESS_CATCHES_MAX 512

// The records' entries the save holds: rooms by their record ids, bosses and final rooms, the Nightmare codex's
// species and forms (the Nightmares and the special forms together), and the buff compendium's cards
#define ENTRALINK_RECORDS_ROOMS_MAX 128
#define ENTRALINK_RECORDS_BOSSES_MAX 16
#define ENTRALINK_RECORDS_CODEX_MAX 64
#define ENTRALINK_RECORDS_CARDS_MAX 128

// The most entries a list of the Entree holds (Nightmares, Bosses, Special, Catchable, Buffs)
#define ENTREE_LIST_MAX 160

#endif // POKEBW2_CONSTANTS_ENTRALINK_H
