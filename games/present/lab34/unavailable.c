#include "provider.h"

/* Default build: no cooperating renderer is linked. */
int lab34_connect(int app,x2_provider *provider)
{
    (void)app;
    (void)provider;
    return 0;
}
