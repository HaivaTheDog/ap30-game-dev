#ifndef DOLPHIN_CORE_H
#define DOLPHIN_CORE_H
#include <stdint.h>
/* Two care modes: PASSIVE (shown as Passive, no decay) and ACTIVE (needs
 * fall on real time, music cheers it up). MUSIC is a retired mode that saves
 * from older builds may hold; it is run as ACTIVE. */
enum { CHILL, CLASSIC, MUSIC };
#define PASSIVE CHILL
#define ACTIVE CLASSIC
enum { FLAG_SICK=1, FLAG_SLEEPING=2, FLAG_DEAD=4, FLAG_DANCING=8, FLAG_BREACHING=16, FLAG_EXTRA_TIME=32 };
typedef enum { ACT_FEED, ACT_CLEAN, ACT_PLAY, ACT_MODE, ACT_NEW_CALF } DolphinAction;
#pragma pack(push,1)
typedef struct {
    uint8_t magic_ver, checksum, care_mode, stage;
    uint8_t hunger, cleanliness, happiness, flags;
    uint16_t growth_mins, grace_sec;
    uint32_t last_rtc_sec;
    uint16_t decay_sec;
    /* clock_source: bits 0-1 the clock, 2-4 the look, 5-7 how tired the
     * ball game has made it (fish caught lately, 0..7). */
    uint8_t growth_sec, clock_source;
} DolphinState;
/* The dolphin's colouring, kept in clock_source's spare bits so the record
 * keeps its size: 0 is the original blue. */
#define DOLPHIN_LOOKS 8u
#define CLOCK_OF(s) ((s)->clock_source&3u)
#define LOOK_OF(s) (((unsigned)(s)->clock_source>>2)&7u)
#define TIRED_OF(s) (((unsigned)(s)->clock_source>>5)&7u)
#pragma pack(pop)
/* Lifetime record kept beside the dolphin. Shells come from hours of music
 * listened to, in any mode. Day, bond and daily rewards use the four
 * bytes that used to hold a duplicate of total_music. */
typedef struct {
    uint8_t magic, checksum;
    uint16_t care;
    uint32_t age_sec, music_sec;
    uint16_t day;
    uint8_t bond, today;
    /* The ball game: fish in the bucket and points toward the next one.
     * game is GAME_MAGIC once set up (older saves had a record time here).
     * best is the longest rally, bounces without a miss, in any mode. */
    uint8_t fish, points, game, best;
    uint32_t total_music;
    uint16_t ever;
    uint8_t adults, lost;
} DolphinLog;
typedef char dolphin_size_check[sizeof(DolphinState)<=24 ? 1 : -1];
typedef char dolphin_log_check[sizeof(DolphinLog)==28 ? 1 : -1];
enum { SHELLS=10 };
/* Care mistakes (times the current dolphin fell sick) live in the top six
 * bits of ever, above the shell bits; they reset with each calf. */
#define LOG_MISTAKES(l) ((unsigned)(l)->ever>>SHELLS)
/* While healthy, grace_sec holds Clean's rest instead: seconds of wall
 * time in ACTIVE. */
enum { CLEAN_REST=1800, CLEAN_AMOUNT=30 };
/* A sick pet uses a spare flag as bit 16 of its countdown. Existing sick
 * saves retain their remaining seconds. Healthy saves use the Clean timer. */
enum { SICK_GRACE=86400 };
static inline unsigned sick_seconds(const DolphinState *s) {
    return s->grace_sec+((s->flags&FLAG_EXTRA_TIME)?65536u:0);
}
enum { VISIT, MEAL, SONG, RALLY, WASH, CHECK_DAY };
enum { DID_CARE=1, DID_RALLY=2, DID_WISH=4, DID_RETURN=8 };
unsigned log_wish(const DolphinLog *,const DolphinState *);
unsigned log_activity(DolphinLog *,DolphinState *,unsigned event);
/* Music fills happiness, fast when
 * the dolphin is sad and slower as it fills: JOY_LOW points a minute below
 * 50, JOY_MID below 80, JOY_HIGH above (about 50 minutes from empty). Each
 * fish fed costs FEED_DIRT cleanliness in ACTIVE. */
enum { JOY_LOW=3, JOY_MID=2, JOY_HIGH=1, FEED_DIRT=5 };
/* The ball game: a good bounce scores 1, a perfect one 2; FISH_POINTS make a
 * fish. Music can refill an empty bucket in Active. A little play cheers the dolphin up:
 * while fewer than FISH_FUN fish were caught lately, a fish (ACT_PLAY) adds
 * FISH_JOY happiness; after that it is tired and each costs FISH_TIRE in
 * ACTIVE. It rests off a fish every TIRED_SEC of wall time. The bucket holds
 * FISH_MAX, past which a catch is let go. A new calf starts with at least
 * FISH_START. */
enum { FISH_POINTS=10, FISH_MAX=50, FISH_START=5, FISH_JOY=3, FISH_FUN=3, FISH_TIRE=2,
       TIRED_SEC=1440, GAME_MAGIC=0xf1 };
extern const uint16_t shell_hours[SHELLS];
void dolphin_init(DolphinState *);
int dolphin_valid(const DolphinState *);
uint32_t dolphin_tick(DolphinState *,uint32_t,uint8_t,uint32_t,uint8_t,uint8_t);
void dolphin_set_mode(DolphinState *,uint8_t);
void dolphin_set_look(DolphinState *,unsigned);
int dolphin_action(DolphinState *,DolphinAction);
void log_init(DolphinLog *);
int log_valid(const DolphinLog *);
unsigned log_shells(uint32_t tide);
void log_tick(DolphinLog *,const DolphinState *before,const DolphinState *after,
              uint32_t elapsed,uint32_t play);
void log_new_calf(DolphinLog *);
void log_care(DolphinLog *);
void log_game_fix(DolphinLog *);
int log_take_fish(DolphinLog *);
unsigned log_add_points(DolphinLog *,unsigned points);
int log_rally(DolphinLog *,unsigned bounces);
#endif
