#include "stream.h"
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/mman.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

extern int test_app;
int test_next(void *,x2_frame *);
void test_retire(void *,uint64_t,uint64_t);

int main(void)
{
    test_app=(int)getpid();
    unsigned pairs=99,attempts=0;
    assert(lab34_wait(test_app+1,&pairs,&attempts)==LAB34_PROTOCOL && attempts==1 && !pairs);
    assert(lab34_request(test_app+1,&pairs)==LAB34_PROTOCOL);
    assert(lab34_request(test_app,&pairs)==LAB34_ABSENT && !pairs);
    char name[64];
    snprintf(name,sizeof name,"/openframe-test34-%d",test_app);
    int fd=shm_open(name,O_CREAT|O_EXCL|O_RDWR,0600);
    assert(fd>=0);
    assert(lab34_request(test_app,&pairs)==LAB34_PROTOCOL && !pairs);
    assert(!ftruncate(fd,64));
    assert(lab34_wait(test_app,&pairs,&attempts)==LAB34_PROTOCOL && attempts==1 && !pairs);
    assert(!ftruncate(fd,16384));
    assert(lab34_request(test_app,&pairs)==LAB34_PROTOCOL && !pairs);
    x2_stream empty={0};
    assert(lab34_serve(test_app,&empty,&pairs)==LAB34_TRANSPORT);
    assert(!close(fd) && !shm_unlink(name));
    pid_t pid=fork();
    assert(pid>=0);
    if (!pid) {
        x2_stream stream={.next=test_next,.retire=test_retire};
        assert(lab34_connect(test_app,&stream.owner)==1);
        stream.owner.acquire=NULL;
        assert(!lab34_serve(test_app,&stream,&pairs) && pairs==2);
        return 0;
    }
    int rc=lab34_wait(test_app,&pairs,&attempts);
    assert(attempts>=1 && attempts<=501);
    int status;
    assert(waitpid(pid,&status,0)==pid && WIFEXITED(status) && !WEXITSTATUS(status));
    assert(!rc && pairs==2);
    assert(lab34_request(test_app,&pairs)==LAB34_ABSENT && !pairs);
    printf("host: two-process X2 session completed, simulated flips, offer removed, attempts=%u\n",attempts);
    return 0;
}
