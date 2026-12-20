#ifndef OPENFRAME_VULKAN_PARITY_H
#define OPENFRAME_VULKAN_PARITY_H

#include "compute.h"
#include "quality.h"

typedef bool (*CheckPair)(void *context, const char *name, const Image *a, const Image *b);

bool check_protocol_pairs(CheckPair check, void *context);
void pack_frame(const Image *frame, uint32_t *words, size_t stride);
bool check_motion_parity(Compute *compute, bool inject_mismatch);

#endif
