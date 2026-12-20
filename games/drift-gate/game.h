#ifndef DRIFT_GATE_GAME_H
#define DRIFT_GATE_GAME_H
enum { DRIFT_LEFT=1, DRIFT_RIGHT=2, DRIFT_RESTART=4, DRIFT_RENDER=64, DRIFT_DISPLAY=128 };
typedef struct drift_game {
    unsigned tick, score, best;
    int x, previous_x, crashed, moving;
} drift_game;
void drift_init(drift_game *);
unsigned drift_replay(unsigned tick);
int drift_step(drift_game *, unsigned controls);
/* Tightly packed FP32 RGBA, R, RG, RGBA, RGBA. Last two are optional. */
void drift_render(const drift_game *, float *, float *, float *, float *, float *);
#endif
