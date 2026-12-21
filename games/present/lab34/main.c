#define VK_NO_PROTOTYPES
#include "stream.h"
#include <stdio.h>

extern int sceSystemServiceGetAppIdOfRunningBigApp(void);

static int report(int code,const char *message)
{
    puts(message);
#ifndef LAB_HOST
    /* A launcher may not forward stdout. Publish only the lab outcome. */
    FILE *file=fopen("/data/openframe/lab34-status.txt","w");
    if (file) {
        fprintf(file,"%s exit=%d\n",message,code);
        fclose(file);
    }
#endif
    return code;
}

int main(void)
{
    int app=sceSystemServiceGetAppIdOfRunningBigApp();
    unsigned pairs=0,attempts=1;
    if (!lab34_target(app)) return report(1,"lab=34 target=unmatched pairs=0");
    int rc;
#ifdef LAB34_LOCAL
    x2_provider p={0};
    rc=lab34_connect(app,&p)==1?lab34_session(app,&p,NULL,&pairs):LAB34_ABSENT;
    const char *path="local";
#else
    rc=lab34_wait(app,&pairs,&attempts);
    const char *path="control";
#endif
    if (!lab34_target(app)) return report(1,"lab=34 target=changed");
    const char *reason=rc==0?"confirmed":rc==LAB34_ABSENT?"no-offer":
        rc==LAB34_TRANSPORT?"transport-error":rc==LAB34_PROTOCOL?"invalid-offer":
        rc==LAB34_TIMEOUT?"timeout":rc==LAB34_UNDRAINED?"unresolved-leases":"provider-failed";
    char message[160];
    snprintf(message,sizeof message,"lab=34 target=PPSA01547 path=%s flow=33 requested_factor=2 attempts=%u pairs=%u reason=%s",
             path,attempts,pairs,reason);
    return report(rc,message);
}
