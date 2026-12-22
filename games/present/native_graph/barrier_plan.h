/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OPENFRAME_NATIVE_BARRIER_PLAN_H
#define OPENFRAME_NATIVE_BARRIER_PLAN_H

#include <string.h>
#include "ng_graph.h"

struct native_barrier_plan {
    uint16_t pass[NG_GRAPH_PASSES_MAX]; /* original index for each scheduled slot */
    uint8_t first[NG_GRAPH_PASSES_MAX]; /* first scheduled pass in its layer */
};

/* Scratch and added can alias the same output surface. Multiple bindings of
 * each external role refer to the same surface. Work images are disjoint.
 * Older and newer can alias on seed, but both are read-only. */
static inline unsigned native_resource(const struct ng_graph *g, unsigned image)
{
    unsigned role = g->images[image].role;
    if (role == NGP_SCRATCH) role = NGP_ADDED;
    return role == NGP_WORK ? image : NG_GRAPH_IMAGES_MAX + role;
}

/* Sort each list by dependency depth without moving any pass across a list
 * boundary. Reads wait for earlier writes. Writes wait for both earlier
 * reads and earlier writes. Keep original order within each layer. */
static inline void native_plan_barriers(const struct ng_graph *g, struct native_barrier_plan *plan)
{
    for (unsigned i = 0; i < g->pack->list_count; ++i) {
        const struct ngp_list *list = g->lists + i;
        uint16_t read[NG_GRAPH_IMAGES_MAX + NGP_ROLES] = {0};
        uint16_t written[NG_GRAPH_IMAGES_MAX + NGP_ROLES] = {0};
        uint16_t levels[NG_GRAPH_PASSES_MAX];
        uint16_t offsets[NG_GRAPH_PASSES_MAX + 1] = {0};
        unsigned max = 0;
        for (unsigned j = 0; j < list->pass_count; ++j) {
            const struct ngp_pass *pass = g->passes + list->first_pass + j;
            unsigned level = 1;
            for (unsigned k = 0; k < pass->bind_count; ++k) {
                const struct ngp_bind *bind = g->binds + pass->first_bind + k;
                if (bind->kind == NGP_BLOCK) continue;
                unsigned id = native_resource(g, bind->image);
                if (level <= written[id]) level = written[id] + 1;
                if (bind->kind == NGP_WRITE && level <= read[id]) level = read[id] + 1;
            }
            levels[j] = (uint16_t)level;
            ++offsets[level];
            if (max < level) max = level;
            for (unsigned k = 0; k < pass->bind_count; ++k) {
                const struct ngp_bind *bind = g->binds + pass->first_bind + k;
                if (bind->kind == NGP_BLOCK) continue;
                unsigned id = native_resource(g, bind->image);
                if (bind->kind == NGP_WRITE) written[id] = (uint16_t)level;
                else if (read[id] < level) read[id] = (uint16_t)level;
            }
        }
        memset(plan->first + list->first_pass, 0, list->pass_count);
        unsigned start = list->first_pass;
        for (unsigned level = 1; level <= max; ++level) {
            unsigned n = offsets[level];
            if (n) plan->first[start] = 1;
            offsets[level] = (uint16_t)start;
            start += n;
        }
        for (unsigned j = 0; j < list->pass_count; ++j)
            plan->pass[offsets[levels[j]]++] = (uint16_t)(list->first_pass + j);
    }
}
#endif
