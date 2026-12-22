/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "init59.h"
#include <ps5platform/klog.h>
#include <stdio.h>

extern int sceSystemServiceLoadExec(const char *, const char *const []);
extern int sceKernelUsleep(unsigned);

int main(void)
{
    char message[96];
    sceKernelDebugOutText(0, "[PresentLab] build=60 standalone AGC synthetic probe\n");
    int32_t status = lab_init59_run();
    snprintf(message, sizeof message, "[PresentLab] lab60 status=%d\n", status);
    sceKernelDebugOutText(0, message);
    sceKernelDebugOutText(0, status ? "[PresentLab] FAIL requesting shell exit\n" :
                                     "[PresentLab] COMPLETE requesting shell exit\n");
    sceSystemServiceLoadExec("exit", NULL);
    for (;;) sceKernelUsleep(250000);
}
