# Drift Gate v1

Steer through a sequence of gates and try to beat your best score.
Passing through the opening scores a point. Hitting a gate stops the run.

Build a turn-based terminal version with a C99 compiler.

```sh
cc -std=c99 -O2 game.c terminal.c -o drift-gate
./drift-gate
```

Enter A or D to steer one pixel left or right. Use Enter or a period
to advance a tick, R to restart and Q to quit. You can enter several
commands on a line. The terminal view shows the track and scores in text.
The game renderer also supplies color and a separate HUD to the native adapter.

Run the standalone tests with the same compiler.

```sh
cc -std=c99 -Wall -Wextra -Werror game.c test_game.c -o test-game
./test-game
```

The scene is 64×64 linear FP32 RGBA with a forward depth plane and current
to previous motion in render pixels, positive right and down. The optional
128×128 scene uses nearest-neighbor expansion. The separate 128×128 HUD uses
linear FP32 RGBA with straight alpha. The game uses an orthographic raster
and zero jitter. Depth values encode ordered plane layers.

For a deterministic run, call `drift_step` with `drift_replay(game.tick)`
before each render. Restart resets the obstacle sequence and preserves the
best score. The replay clears all eight gates of the repeating course.
