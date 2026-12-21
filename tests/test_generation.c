#include <openframe/generation.h>
#include <stdio.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "Failed: %s\n", #x); return 1; } } while (0)

static int ok(void *user) { return user != NULL; }
static void clear(void *user) { (void)user; }
static int record(void *user, void *cmd, const of_interpolation_input *a,
                  const of_interpolation_input *b, const void *output)
{
    return cmd == user && output && a->session == 7 && b->sequence == *(uint64_t *)user;
}

int main(void)
{
    of_generation s = {0};
    of_interpolation_backend backend = {ok, record, ok, clear, clear};
    int x = 0, y = 0, out = 0;
    uint64_t seq = 100;
#define RECORD() of_generation_record(&s, &seq, &x, &y, &out)
    CHECK(!of_generation_seed(&s, OF_PACING_FIXED, 7, seq));
    CHECK(of_generation_open(&s, &backend, &seq));
    CHECK(!of_generation_source(&s, 7, 1, 100));
    CHECK(of_generation_seed(&s, OF_PACING_ADAPTIVE, 7, seq));
    CHECK(!of_generation_source(&s, 8, 101, 100));
    CHECK(!of_generation_source(&s, 7, 102, 100));
    for (unsigned id = 1; id <= 600; ++id) {
        ++seq;
        unsigned tick = id % 300;
        unsigned heavy = tick >= 61 && tick <= 180;
        of_pacing_action action = of_generation_source(&s, 7, seq, heavy ? 26000 : 3000);
        CHECK(!of_generation_source(&s, 7, seq + 1, 10));
        if (tick >= 62 && tick < 192) {
            CHECK(action == OF_PACING_DIRECT && !RECORD());
            CHECK(!of_generation_midpoint(&s, seq, 7100, 0, 0));
        } else {
            CHECK(action == OF_PACING_X2 && !of_generation_real(&s, seq));
            CHECK(RECORD() && !RECORD());
            CHECK(!of_generation_close(&s) && !of_generation_seed(&s, OF_PACING_FIXED, 7, seq));
            CHECK(!of_generation_midpoint(&s, seq, 7100, 0, 0));
            CHECK(of_generation_finish(&s, 1) && !of_generation_finish(&s, 1));
            CHECK(!of_generation_real(&s, seq));
            CHECK(!of_generation_midpoint(&s, seq + 1, 7100, 0, 0));
            CHECK(of_generation_midpoint(&s, seq, 7100, 16683, 16683));
        }
        CHECK(!of_generation_real(&s, seq - 1));
        CHECK(of_generation_real(&s, seq) && !of_generation_real(&s, seq));
    }
    CHECK(s.confirmed == 600 && s.midpoints == 340 && s.direct == 260);
    CHECK(s.graph.completed == 340 && s.graph.seeded == 3);
    CHECK(of_generation_source(&s, 7, ++seq, 3000) == OF_PACING_X2);
    CHECK(RECORD() && !of_generation_finish(&s, 0));
    CHECK(!of_generation_real(&s, seq) && !of_generation_source(&s, 7, seq + 1, 100));
    CHECK(of_generation_seed(&s, OF_PACING_FIXED, 7, seq));
    CHECK(!s.confirmed && !s.midpoints && !s.direct);
    CHECK(of_generation_source(&s, 7, ++seq, 3000) == OF_PACING_X2);
    CHECK(!of_generation_record(&s, &seq, &x, &x, &out));
    CHECK(RECORD() && of_generation_finish(&s, 1));
    CHECK(of_generation_midpoint(&s, seq, 7100, 0, 0) == 7500);
    CHECK(of_generation_real(&s, seq) && s.graph.seeded == 4);
    CHECK(of_generation_close(&s) && !of_generation_close(&s));
    return 0;
}
