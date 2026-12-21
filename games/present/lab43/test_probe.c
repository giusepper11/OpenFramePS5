#include "surface.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

/* The parent PID is the simulated foreground application ID. */
#ifdef MOCK_TITLE
int sceSystemServiceGetAppIdOfRunningBigApp(void) { return (int)getppid(); }
int sceSystemServiceGetAppTitleId(int app,char *title)
{
    assert(app==(int)getppid());
    strcpy(title,getenv("TEST_MISMATCH")?"PPSA00000":"PPSA01547");
    return 0;
}
#else
int main(int argc,char **argv)
{
    assert(argc==2);
    of43_stream tx={0};
    assert(of43_create(&tx,(int)getpid(),9,0)==OF43_OK);
    pid_t child=fork();
    assert(child>=0);
    if (!child) {
        execl(argv[1],argv[1],(char *)NULL);
        _exit(127);
    }
    for (unsigned n=0;n<2;n++) {
        uint32_t *pixels;
        assert(of43_begin(&tx,n,&pixels)==OF43_OK);
        memset(pixels,16+n,OF43_BYTES);
        assert(of43_commit(&tx)==OF43_OK);
        for (unsigned j=0;j<7000 && !of43_idle(&tx);j++) {
            struct timespec t={0,1000000};
            nanosleep(&t,NULL);
        }
        if (!of43_idle(&tx)) { of43_close(&tx); return 1; }
    }
    int status;
    assert(of43_close(&tx)==OF43_OK);
    assert(waitpid(child,&status,0)==child && WIFEXITED(status) && !WEXITSTATUS(status));
    return 0;
}
#endif
