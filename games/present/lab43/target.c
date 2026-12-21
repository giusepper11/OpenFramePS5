#include <string.h>
extern int sceSystemServiceGetAppIdOfRunningBigApp(void);
extern int sceSystemServiceGetAppTitleId(int,char *);
int lab34_target(int app)
{
    char title[64]={0};
    return app>0 && app==sceSystemServiceGetAppIdOfRunningBigApp() &&
           !sceSystemServiceGetAppTitleId(app,title) &&
           !memcmp(title,"PPSA01547",sizeof "PPSA01547");
}
