// custom_tune.h — your own melodies for the robot
// Tune 1 (melody[] + tempo[])                         -> plays at power on, Serial: sing custom
// Tune 2 (optional, see the end of this file)      -> Serial: sing custom2
// Durations are note types (4 = 1/4, 12 = 1/12 ...): the firmware plays 1000 / value ms,
// then waits CUSTOM_GAP_PCT % of that before the next note.

#define CUSTOM_PLAY_ON_BOOT 1
#define CUSTOM_PLAY_ON_FULL 0
#define CUSTOM_GAP_PCT 30

#ifndef REST
#define REST 0
#endif
// ---- notes used below ----
#define NOTE_C5 523
#define NOTE_D5 587
#define NOTE_E5 659
#define NOTE_G5 784
#define NOTE_A5 880
#define NOTE_C6 1047

// Power-on tune: a short original jingle. Replace it with your own melody.
// Durations are note types: 8 = 1/8 note, 4 = 1/4 note ...
static const int melody[] = {
  NOTE_C5, NOTE_E5, NOTE_G5, NOTE_C6, REST, NOTE_A5, NOTE_C6, NOTE_G5, NOTE_E5, NOTE_G5, NOTE_C6,
};
static const int tempo[] = {
  12, 12, 12, 6, 12, 12, 8, 8, 12, 12, 3,
};

#define CUSTOM_NOTES  melody
#define CUSTOM_DIV    tempo
// Optional second tune (Serial: sing custom2): define CUSTOM2_NOTES / CUSTOM2_DIV the same way.
