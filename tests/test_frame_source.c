#include <openframe/openframe.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(x) do { if (!(x)) { fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

struct surface { unsigned char pixels[16]; int ready, held; };
struct producer { struct surface slots[3]; unsigned acquisitions, releases; };

static of_source_status acquire(void *user, const of_completed_color *frame)
{
    struct producer *p = user;
    for (unsigned i = 0; i < 3; ++i) if (frame->surface == &p->slots[i]) {
        struct surface *s = &p->slots[i];
        if (!s->ready) return OF_SOURCE_PENDING;
        if (s->held) return OF_SOURCE_UNAVAILABLE;
        s->held = 1;
        ++p->acquisitions;
        return OF_SOURCE_OK;
    }
    return OF_SOURCE_UNAVAILABLE;
}

static void release(void *user, const of_completed_color *frame)
{
    struct producer *p = user;
    for (unsigned i = 0; i < 3; ++i) if (frame->surface == &p->slots[i]) {
        CHECK(p->slots[i].held == 1);
        p->slots[i].held = 0;
        ++p->releases;
        return;
    }
    CHECK(0);
}

static of_completed_color render(struct producer *p, unsigned slot, uint64_t id, uint64_t t)
{
    struct surface *surface = &p->slots[slot];
    CHECK(!surface->held);
    memset(surface->pixels, (int)id & 255, sizeof surface->pixels);
    surface->ready = 1;
    return (of_completed_color){OF_SOURCE_VERSION, sizeof(of_completed_color),
        1, id, t, 2, 2, OF_COLOR_RGBA8, OF_COLOR_SRGB, 1, surface};
}

static int pixels_match(const of_completed_color *frame)
{
    const struct surface *s = frame->surface;
    if (!s->held) return 0;
    for (unsigned i = 0; i < sizeof s->pixels; ++i)
        if (s->pixels[i] != (frame->id & 255)) return 0;
    return 1;
}

static of_frame_source *source(struct producer *p)
{
    of_frame_source *s = NULL;
    of_source_config config = {OF_SOURCE_VERSION, sizeof config, 1, p, acquire, release};
    CHECK(of_source_create(&config, &s) == OF_SOURCE_OK);
    return s;
}

static void test_pair(void)
{
    struct producer p = {0};
    of_frame_source *s = source(&p);
    of_color_pair pair = {0};
    pair.current.id = 99;
    of_completed_color a = render(&p, 0, 1, 100);
    of_completed_color b = render(&p, 1, 2, 33333);
    CHECK(of_source_offer(s, &a, &pair) == OF_SOURCE_WARMUP);
    CHECK(pair.current.id == 99 && p.slots[0].held);
    p.slots[1].ready = 0;
    CHECK(of_source_offer(s, &b, &pair) == OF_SOURCE_PENDING);
    CHECK(pair.current.id == 99 && p.acquisitions == 1 && p.releases == 0);
    p.slots[1].ready = 1;
    CHECK(of_source_offer(s, &b, &pair) == OF_SOURCE_PAIR);
    CHECK(pair.previous.id == 1 && pair.current.id == 2);
    CHECK(pair.previous.timestamp_us == 100 && pair.current.timestamp_us == 33333);
    CHECK(pixels_match(&pair.previous) && pixels_match(&pair.current));

    of_frame former = {OF_API_VERSION, pair.previous.width, pair.previous.height,
        pair.previous.timestamp_us, pair.previous.surface, NULL, NULL};
    of_frame later = {OF_API_VERSION, pair.current.width, pair.current.height,
        pair.current.timestamp_us, pair.current.surface, NULL, NULL};
    of_plan plan;
    CHECK(of_plan_frame(&former, &later, &plan) == OF_OK && plan.path == OF_COLOR_ONLY);

    of_completed_color c = render(&p, 2, 3, 66666);
    CHECK(of_source_offer(s, &c, &pair) == OF_SOURCE_BUSY);
    CHECK(of_source_reset(s) == OF_SOURCE_BUSY);
    CHECK(of_source_destroy(&s) == OF_SOURCE_BUSY && s);
    CHECK(of_source_finish(s, 2) == OF_SOURCE_INVALID);
    CHECK(p.releases == 0 && p.acquisitions == 2);
    CHECK(of_source_finish(s, 1) == OF_SOURCE_OK);
    CHECK(!p.slots[0].held && p.slots[1].held);

    /* A two-slot producer may reuse only the retired older surface. */
    c = render(&p, 0, 3, 66666);
    CHECK(of_source_offer(s, &c, &pair) == OF_SOURCE_PAIR);
    CHECK(pair.previous.id == 2 && pair.current.id == 3);
    CHECK(pixels_match(&pair.previous) && pixels_match(&pair.current));
    CHECK(of_source_finish(s, 0) == OF_SOURCE_OK);
    CHECK(p.releases == p.acquisitions);
    CHECK(of_source_finish(s, 1) == OF_SOURCE_INVALID);
    CHECK(of_source_destroy(&s) == OF_SOURCE_OK && !s);
}

static void test_errors_and_discontinuities(void)
{
    struct producer p = {0};
    of_frame_source *s = source(&p);
    of_color_pair pair = {0};
    pair.current.id = 123;
    of_completed_color a = render(&p, 0, 4, 1000);
    CHECK(of_source_offer(s, &a, &pair) == OF_SOURCE_WARMUP);
    of_completed_color b = render(&p, 1, 5, 2000);
    of_completed_color invalid = b;
    invalid.view = 2;
    CHECK(of_source_offer(s, &invalid, &pair) == OF_SOURCE_INVALID);
    invalid = b; invalid.width = 0;
    CHECK(of_source_offer(s, &invalid, &pair) == OF_SOURCE_INVALID);
    invalid = b; invalid.surface = NULL;
    CHECK(of_source_offer(s, &invalid, &pair) == OF_SOURCE_INVALID);
    invalid = b; invalid.layout = 0;
    CHECK(of_source_offer(s, &invalid, &pair) == OF_SOURCE_INVALID);
    invalid = b; invalid.version = OF_SOURCE_VERSION + 1;
    CHECK(of_source_offer(s, &invalid, &pair) == OF_SOURCE_UNSUPPORTED);
    invalid = b; invalid.transfer = 0;
    CHECK(of_source_offer(s, &invalid, &pair) == OF_SOURCE_UNSUPPORTED);
    invalid = b; invalid.format = 0;
    CHECK(of_source_offer(s, &invalid, &pair) == OF_SOURCE_UNSUPPORTED);
    invalid = b; invalid.id = a.id;
    CHECK(of_source_offer(s, &invalid, &pair) == OF_SOURCE_INVALID);
    invalid = b; invalid.timestamp_us = a.timestamp_us;
    CHECK(of_source_offer(s, &invalid, &pair) == OF_SOURCE_INVALID);
    invalid = b; invalid.surface = a.surface;
    CHECK(of_source_offer(s, &invalid, &pair) == OF_SOURCE_INVALID);
    invalid = b; invalid.size = 0;
    CHECK(of_source_offer(s, &invalid, &pair) == OF_SOURCE_INVALID);
    invalid = b; invalid.surface = &invalid;
    CHECK(of_source_offer(s, &invalid, &pair) == OF_SOURCE_UNAVAILABLE);
    CHECK(p.acquisitions == 1 && p.releases == 0 && pair.current.id == 123);

    b = render(&p, 1, 6, 2000);
    CHECK(of_source_offer(s, &b, &pair) == OF_SOURCE_WARMUP); /* skipped ID */
    CHECK(p.releases == 1 && !p.slots[0].held && p.slots[1].held);
    of_completed_color c = render(&p, 0, 7, 3000);
    c.width = 4;
    CHECK(of_source_offer(s, &c, &pair) == OF_SOURCE_WARMUP);
    b = render(&p, 1, 8, 4000); b.width = 4; b.format = OF_COLOR_BGRA8;
    CHECK(of_source_offer(s, &b, &pair) == OF_SOURCE_WARMUP);
    c = render(&p, 0, 9, 5000); c.width = 4; c.format = OF_COLOR_BGRA8; c.layout = 2;
    CHECK(of_source_offer(s, &c, &pair) == OF_SOURCE_WARMUP);
    b = render(&p, 1, 10, 6000); b.width = 4; b.format = OF_COLOR_BGRA8; b.layout = 2;
    b.transfer = OF_COLOR_LINEAR;
    CHECK(of_source_offer(s, &b, &pair) == OF_SOURCE_WARMUP);
    CHECK(pair.current.id == 123);
    CHECK(of_source_reset(s) == OF_SOURCE_OK);
    CHECK(p.acquisitions == p.releases);
    CHECK(of_source_reset(s) == OF_SOURCE_OK);
    a = render(&p, 0, 1, 5);
    CHECK(of_source_offer(s, &a, &pair) == OF_SOURCE_WARMUP);
    CHECK(of_source_destroy(&s) == OF_SOURCE_OK && !s);
    CHECK(p.acquisitions == p.releases);
}

static void test_config(void)
{
    struct producer p = {0};
    of_frame_source *s = NULL;
    of_source_config c = {OF_SOURCE_VERSION, sizeof c, 1, &p, acquire, release};
    CHECK(of_source_create(NULL, &s) == OF_SOURCE_INVALID);
    CHECK(of_source_create(&c, NULL) == OF_SOURCE_INVALID);
    c.version = 0; CHECK(of_source_create(&c, &s) == OF_SOURCE_UNSUPPORTED);
    c.version = OF_SOURCE_VERSION; c.size = 0;
    CHECK(of_source_create(&c, &s) == OF_SOURCE_INVALID);
    c.size = sizeof c; c.release = NULL;
    CHECK(of_source_create(&c, &s) == OF_SOURCE_INVALID);
    c.release = release; c.view = 0;
    CHECK(of_source_create(&c, &s) == OF_SOURCE_INVALID);
    CHECK(!s && of_source_destroy(&s) == OF_SOURCE_OK);
}

int main(void)
{
    test_config();
    test_pair();
    test_errors_and_discontinuities();
    if (failures) return EXIT_FAILURE;
    puts("Completed frame source checks passed (synthetic producer).");
    return EXIT_SUCCESS;
}
