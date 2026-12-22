/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OPENFRAME_NATIVE_GRAPH_INIT59_H
#define OPENFRAME_NATIVE_GRAPH_INIT59_H

#include <stdint.h>

/* Call once from the process entry point, before any graphics initialization.
 * Exit the process on either result without entering the Vulkan path. */
int32_t lab_init59_run(void);

#endif
