#include <openframe/openframe.h>
#include <stdlib.h>

struct of_frame_source {
    of_source_config config;
    of_completed_color previous, current;
    int has_current, pair;
};

static int known_color(const of_completed_color *f)
{
    return (f->format >= OF_COLOR_RGBA8 && f->format <= OF_COLOR_RGB10A2) &&
           (f->transfer >= OF_COLOR_LINEAR && f->transfer <= OF_COLOR_PQ);
}

static int consecutive(const of_completed_color *a, const of_completed_color *b)
{
    return b->id - a->id == 1 && a->width == b->width && a->height == b->height &&
           a->format == b->format && a->transfer == b->transfer && a->layout == b->layout;
}

static void drop(of_frame_source *s, of_completed_color *f)
{
    s->config.release(s->config.user, f);
    *f = (of_completed_color){0};
}

of_source_status of_source_create(const of_source_config *config, of_frame_source **out)
{
    if (!config || !out || *out || config->size < sizeof *config)
        return OF_SOURCE_INVALID;
    if (config->version != OF_SOURCE_VERSION)
        return OF_SOURCE_UNSUPPORTED;
    if (!config->view || !config->acquire || !config->release)
        return OF_SOURCE_INVALID;

    of_frame_source *source = calloc(1, sizeof *source);
    if (!source) return OF_SOURCE_UNAVAILABLE;
    source->config = *config;
    *out = source;
    return OF_SOURCE_OK;
}

of_source_status of_source_offer(of_frame_source *s, const of_completed_color *f,
                                 of_color_pair *out)
{
    if (!s || !f || !out || f->size < sizeof *f)
        return OF_SOURCE_INVALID;
    if (f->version != OF_SOURCE_VERSION)
        return OF_SOURCE_UNSUPPORTED;
    if (s->pair) return OF_SOURCE_BUSY;
    if (!f->id || f->view != s->config.view || !f->width || !f->height ||
        !f->surface || !f->layout)
        return OF_SOURCE_INVALID;
    if (!known_color(f)) return OF_SOURCE_UNSUPPORTED;
    if (s->has_current && (f->id <= s->current.id ||
        f->timestamp_us <= s->current.timestamp_us || f->surface == s->current.surface))
        return OF_SOURCE_INVALID;

    /* Copy the descriptor before asking the producer to retain its surface.
     * Until the callback confirms readiness, no history changes. */
    of_completed_color next = *f;
    of_source_status ready = s->config.acquire(s->config.user, &next);
    if (ready != OF_SOURCE_OK)
        return ready == OF_SOURCE_PENDING ? ready : OF_SOURCE_UNAVAILABLE;

    if (!s->has_current || !consecutive(&s->current, &next)) {
        if (s->has_current) drop(s, &s->current);
        s->current = next;
        s->has_current = 1;
        return OF_SOURCE_WARMUP;
    }
    s->previous = s->current;
    s->current = next;
    s->pair = 1;
    *out = (of_color_pair){s->previous, s->current};
    return OF_SOURCE_PAIR;
}

of_source_status of_source_finish(of_frame_source *s, int keep_current)
{
    if (!s || !s->pair || (keep_current != 0 && keep_current != 1))
        return OF_SOURCE_INVALID;
    drop(s, &s->previous);
    if (!keep_current) {
        drop(s, &s->current);
        s->has_current = 0;
    }
    s->pair = 0;
    return OF_SOURCE_OK;
}

of_source_status of_source_reset(of_frame_source *s)
{
    if (!s) return OF_SOURCE_INVALID;
    if (s->pair) return OF_SOURCE_BUSY;
    if (s->has_current) {
        drop(s, &s->current);
        s->has_current = 0;
    }
    return OF_SOURCE_OK;
}

of_source_status of_source_destroy(of_frame_source **s)
{
    if (!s) return OF_SOURCE_INVALID;
    if (!*s) return OF_SOURCE_OK;
    of_source_status status = of_source_reset(*s);
    if (status != OF_SOURCE_OK) return status;
    free(*s);
    *s = NULL;
    return OF_SOURCE_OK;
}
