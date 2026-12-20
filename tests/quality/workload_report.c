#include "workload.h"
#include "progress_work.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static int report(const WorkloadInput *input, const char *name)
{
    WorkloadEstimate e;
    const char *error = workload_estimate(input, &e);
    if (error) {
        fprintf(stderr, "%s: %s\n", name, error);
        return 0;
    }
    const uint64_t fields[] = {
        input->width, input->height, e.search_width, e.search_height,
        e.blocks, e.candidates, e.refinement_blocks, e.refinement_candidates,
        e.global_comparisons, e.borrowed, e.history, e.scratch, e.diagnostics,
        e.peak, e.reads, e.writes
    };
    if (printf("synthetic,%s", name) < 0)
        return 0;
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; ++i)
        if (printf(",%" PRIu64, fields[i]) < 0)
            return 0;
    return putchar('\n') != EOF;
}

static int policies(const unsigned extents[][2])
{
    const char *names[] = {"half","original","corrected","veto","A","B","C"};
    if (puts("kind,method,width,height,local_width,local_height,global_width,global_height,"
             "candidates,refinements,rankings,global_comparisons,evidence_bytes,peak,reads,writes") == EOF)
        return 1;
    for (int i = 0; i < 3; ++i)
        for (int m = 0; m < 7; ++m)
            for (unsigned scale = 1; scale <= 2; ++scale) {
                WorkloadInput in = {extents[i][0],extents[i][1],4*extents[i][0],1,
                                    m ? HIERARCHICAL_SEARCH : HALF_SEARCH,0};
                WorkloadEstimate e;
                const char *error = workload_policy(&in,scale,m >= 5,&e);
                if (error) {
                    fprintf(stderr,"%s\n",error);
                    return 1;
                }
                uint64_t fields[] = {in.width,in.height,e.search_width,e.search_height,
                    e.global_width,e.global_height,e.candidates,e.refinement_candidates,
                    e.rankings,e.global_comparisons,e.evidence_bytes,e.peak,e.reads,e.writes};
                printf("synthetic,%s",names[m]);
                for (size_t j = 0; j < sizeof fields / sizeof fields[0]; ++j)
                    printf(",%" PRIu64,fields[j]);
                putchar('\n');
            }
    return fflush(stdout) == EOF || ferror(stdout);
}

static int sparse(const unsigned extents[][2])
{
    const char *names[] = {"full","direct","verified"};
    puts("kind,global,width,height,blocks_candidates,support,screening,rereads,total,"
         "limit,margin,rank_tests,rank_bytes,peak,reads,writes");
    for (int i = 0; i < 3; ++i) {
        WorkloadInput in = {extents[i][0],extents[i][1],4*extents[i][0],1,HALF_SEARCH,0};
        for (int m = GLOBAL_FULL; m <= GLOBAL_VERIFIED; ++m) {
            WorkloadEstimate e;
            const char *error = workload_sparse(&in,m,m == GLOBAL_VERIFIED ? 12 : 0,&e);
            if (error) {
                fprintf(stderr,"%s\n",error);
                return 1;
            }
            uint64_t fields[] = {in.width,in.height,e.candidates,e.support,e.screening,
                                 e.rescoring,e.global_comparisons,e.global_limit};
            printf("synthetic,%s",names[m]);
            for (size_t j = 0; j < sizeof fields/sizeof fields[0]; ++j)
                printf(",%" PRIu64,fields[j]);
            printf(",%" PRId64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 ",%" PRIu64 "\n",
                   (int64_t)e.global_limit-(int64_t)e.global_comparisons,
                   e.rank_tests,e.rank_bytes,e.peak,e.reads,e.writes);
        }
    }
    return fflush(stdout) == EOF || ferror(stdout);
}

static int progressive(const unsigned extents[][2])
{
    const char *names[] = {"full","uniform-max","extrema-max"};
    puts("kind,global,width,height,block_candidates,scanned,pilot,total,limit,margin,"
         "reductions,rank_tests,moves,hist_reads,hist_writes,temporary,peak,reads,writes");
    for (int i = 0; i < 3; ++i)
        for (int m = EXACT_FULL; m <= EXTREMA_FIRST; ++m) {
            ProgressCost c;
            unsigned w = extents[i][0], h = extents[i][1];
            const char *error = progress_cost(w,h,m,NULL,&c);
            if (error) {
                fprintf(stderr,"%s\n",error);
                return 1;
            }
            printf("synthetic,%s,%u,%u,%" PRIu64 ",%" PRIu64 ",%" PRIu64
                   ",%" PRIu64 ",%" PRIu64 ",%" PRId64,names[m],w,h,c.blocks,
                   c.scanned,c.pilot,c.comparisons,c.limit,c.margin);
            uint64_t fields[] = {c.reductions,c.tests,c.moves,c.histogram_reads,
                c.histogram_writes,c.temporary,c.peak,c.reads,c.writes};
            for (size_t j = 0; j < sizeof fields/sizeof fields[0]; ++j)
                printf(",%" PRIu64,fields[j]);
            putchar('\n');
        }
    return fflush(stdout) == EOF || ferror(stdout);
}

int main(int argc, char **argv)
{
    static const unsigned extents[][2] = {{1280, 720}, {1920, 1080}, {3840, 2160}};
    static const char *const modes[] = {"full", "half", "hierarchical"};
    if (argc == 2 && !strcmp(argv[1],"--compare-progressive-global"))
        return progressive(extents);
    if (argc == 2 && !strcmp(argv[1],"--compare-sparse-global"))
        return sparse(extents);
    if (argc == 2 && !strcmp(argv[1],"--compare-policies"))
        return policies(extents);
    if (argc != 1) {
        fprintf(stderr, "Usage: %s [--compare-policies | --compare-sparse-global | --compare-progressive-global]\n", argv[0]);
        return 1;
    }
    if (puts("kind,mode,width,height,search_width,search_height,blocks,candidates,"
             "refinement_blocks,refinement_candidates,global_comparisons,borrowed,"
             "history,scratch,diagnostics,peak,reads,writes") == EOF)
        return 1;
    for (size_t i = 0; i < sizeof extents / sizeof extents[0]; ++i) {
        for (size_t j = 0; j < sizeof modes / sizeof modes[0]; ++j) {
            WorkloadInput input = {extents[i][0], extents[i][1], 4 * extents[i][0],
                                   1, (enum WorkloadMode)j, 0};
            if (!report(&input, modes[j]))
                return 1;
        }
    }
    return fflush(stdout) == EOF || ferror(stdout);
}
