#include <openframe/interpolation.h>
#include <stdio.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "Failed: %s\n", #x); return 1; } } while (0)

struct fake {
    unsigned opened, records, commits, resets, closed;
    int fail;
};

static int start(void *user)
{
    struct fake *f = user;
    ++f->opened;
    return f->fail != 1;
}

static int record(void *user, void *commands, const of_interpolation_input *a,
                  const of_interpolation_input *b, const void *output)
{
    struct fake *f = user;
    ++f->records;
    return f->fail != 2 && commands == f && a->resource && b->resource && output;
}

static int complete(void *user)
{
    struct fake *f = user;
    ++f->commits;
    return f->fail != 3;
}

static void reset(void *user) { ++((struct fake *)user)->resets; }
static void close_graph(void *user) { ++((struct fake *)user)->closed; }

int main(void)
{
    struct fake f = {0};
    of_interpolation s = {0};
    of_interpolation_backend ops = {start, record, complete, reset, close_graph};
    int x = 0, y = 0, out = 0;
    of_interpolation_input a = {&x, 1, 0}, b = {&y, 1, 1};
#define PAIR() of_interpolation_record(&s, &f, &a, &b, &out)
    CHECK(!PAIR() && !of_interpolation_finish(&s, 1));
    f.fail = 1;
    CHECK(!of_interpolation_open(&s, &ops, &f));
    f.fail = 0;
    CHECK(of_interpolation_open(&s, &ops, &f));
    CHECK(!of_interpolation_open(&s, &ops, &f) && f.opened == 2);
    CHECK(!of_interpolation_record(&s, &f, &a, &b, &x));
    b.resource = &x;
    CHECK(!PAIR());
    b.resource = &y;
    b.session = 2;
    CHECK(!PAIR());
    b.session = 1;
    a.sequence = UINT64_MAX;
    b.sequence = 0;
    CHECK(!PAIR() && !f.records);
    a.sequence = 0;
    b.sequence = 1;
    CHECK(PAIR() && !s.completed && !s.session);
    CHECK(!PAIR() && !of_interpolation_reset(&s) && !of_interpolation_close(&s));
    CHECK(of_interpolation_finish(&s, 1) && !of_interpolation_finish(&s, 1));
    CHECK(s.completed == 1 && s.seeded == 1 && f.commits == 1);
    a.sequence = 1;
    b.sequence = 2;
    CHECK(PAIR() && of_interpolation_finish(&s, 1) && f.resets == 1);
    a.sequence = 4;
    b.sequence = 5;
    CHECK(PAIR() && of_interpolation_finish(&s, 1) && s.seeded == 2);
    a.session = b.session = 2;
    a.sequence = 5;
    b.sequence = 6;
    CHECK(PAIR() && !of_interpolation_finish(&s, 0) && !s.session && f.commits == 3);
    f.fail = 2;
    CHECK(!PAIR() && !s.pending_session);
    f.fail = 3;
    CHECK(PAIR() && !of_interpolation_finish(&s, 1) && !s.session);
    f.fail = 0;
    CHECK(PAIR() && of_interpolation_finish(&s, 1));
    CHECK(s.completed == 4 && s.seeded == 3 && s.last == 6);
    CHECK(of_interpolation_reset(&s) && !s.session);
    CHECK(of_interpolation_close(&s) && !of_interpolation_close(&s) && f.closed == 1);
    CHECK(of_interpolation_open(&s, &ops, &f) && !s.completed && !s.seeded);
    CHECK(of_interpolation_close(&s));
    return 0;
}
