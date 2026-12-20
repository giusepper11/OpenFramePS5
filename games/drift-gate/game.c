#include "game.h"

static int center(unsigned gate)
{
    static const int lanes[] = {24, 39, 32, 44, 26, 20, 36, 42};
    return lanes[gate%8];
}

void drift_init(drift_game *g)
{
    *g = (drift_game){0,0,0,32,32,0,0};
}

unsigned drift_replay(unsigned tick)
{
    unsigned gate = tick/56, step = tick%56;
    int delta = center(gate) - (gate ? center(gate-1) : 32);
    if (step < (unsigned)(delta < 0 ? -delta : delta))
        return delta < 0 ? DRIFT_LEFT : DRIFT_RIGHT;
    return 0;
}

int drift_step(drift_game *g, unsigned controls)
{
    g->previous_x = g->x;
    g->moving = 0;
    if (controls & DRIFT_RESTART) {
        unsigned best = g->best;
        drift_init(g);
        g->best = best;
        return 1;
    }
    if (g->crashed) return 0;
    if ((controls & DRIFT_LEFT) && !(controls & DRIFT_RIGHT) && g->x > 12) --g->x;
    if ((controls & DRIFT_RIGHT) && !(controls & DRIFT_LEFT) && g->x < 51) ++g->x;
    g->moving = 1;
    ++g->tick;
    if (g->tick % 56 == 45) {
        int offset = g->x - center(g->tick/56);
        if (offset < -7 || offset > 7) g->crashed = 1;
        else if (++g->score > g->best) g->best = g->score;
    }
    return 0;
}

static void pixel(float *out, unsigned rgb, float alpha)
{
    for (unsigned c=0; c<3; ++c) {
        float s = ((rgb >> (16-8*c)) & 255)/255.f;
        out[c] = s*s;
    }
    out[3] = alpha;
}

static void box(float *hud, unsigned x, unsigned y, unsigned w, unsigned h,
                unsigned rgb, float alpha)
{
    for (unsigned j=y; j<y+h; ++j) for (unsigned i=x; i<x+w; ++i)
        pixel(hud + 4*(j*128+i),rgb,alpha);
}

static void label(float *hud, unsigned x, unsigned y, const char *s, unsigned rgb)
{
    static const unsigned letters[26] = {
        0x2bed,0,0x7927,0x6b6e,0x79e7,0x79e4,0x796f,0x5bed,0x7497,0,0,
        0x4927,0,0,0x2b6a,0,0,0x6bad,0x79cf,0x7492,0,0,0,0,0,0
    };
    static const unsigned digits[10] = {
        0x7b6f,0x2c97,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf
    };
    for (; *s; ++s, x+=8) {
        unsigned bits = *s >= 'A' && *s <= 'Z' ? letters[*s-'A'] :
                        *s >= '0' && *s <= '9' ? digits[*s-'0'] : 0;
        for (unsigned i=0; i<15; ++i)
            if (bits & (1u << (14-i))) box(hud,x+2*(i%3),y+2*(i/3),2,2,rgb,1);
    }
}

static void score(float *hud, unsigned x, unsigned value)
{
    char digits[4] = {0};
    for (unsigned i=3; i; --i, value/=10) digits[i-1] = (char)('0'+value%10);
    label(hud,x,112,digits,0xffd488);
}

void drift_render(const drift_game *g, float *rgba, float *depth,
                  float *motion, float *display, float *hud)
{
    unsigned phase = g->tick%56;
    for (unsigned y=0; y<64; ++y) for (unsigned x=0; x<64; ++x) {
        unsigned p = y*64+x;
        unsigned scroll = (y+64-g->tick%64)%64;
        unsigned rgb = (x*97u ^ scroll*299u)%101u == 0 ? 0x526c91 : 0x111c35;
        float z = .85f, mx = 0, my = -(float)g->moving;
        if (x>=10 && x<=53) {
            rgb = ((scroll/8+x/8)&1) ? 0x223754 : 0x263b57;
            if (x==10 || x==53) rgb = (scroll&4) ? 0x38819c : 0x325879;
            if ((x==31 || x==32) && (scroll&8)) rgb = 0x314965;
            z = .65f;
            unsigned row = y+56-phase, gate = g->tick/56;
            if (row%56<4 && (row>=56 || gate)) {
                int offset = (int)x-center(gate-(row<56));
                if (offset < -9 || offset > 9) {
                    rgb = row%56==0 ? 0xffc968 : (x/3)&1 ? 0xd56237 : 0xab3640;
                    z = .4f;
                } else if (row%56==0) rgb = 0x42a48c;
            }
        }
        if (y>=44 && y<=52) {
            int width = y<48 ? (int)y-44 : 4;
            int offset = (int)x-g->x;
            if (offset >= -width && offset <= width) {
                rgb = g->crashed ? 0xff914c : offset==0 && y<=48 ? 0xf0ffff :
                      y==52 ? 0xffbf6c : (offset<-1 || offset>1) ? 0x318ab4 : 0x75efd8;
                z = .18f;
                mx = (float)(g->previous_x-g->x);
                my = 0;
            }
        }
        pixel(rgba+4*p,rgb,1);
        depth[p] = z;
        motion[2*p] = mx;
        motion[2*p+1] = my;
        if (display) for (unsigned j=0; j<2; ++j) for (unsigned i=0; i<2; ++i)
            pixel(display+4*((2*y+j)*128+2*x+i),rgb,1);
    }
    if (!hud) return;
    box(hud,0,0,128,128,0,0);
    box(hud,0,0,128,18,0x131d31,.92f);
    box(hud,0,17,128,1,0x51b4ac,1);
    label(hud,25,4,"DRIFT GATE",0xacfff0);
    box(hud,0,106,128,22,0x131d31,.92f);
    label(hud,4,112,"SCORE",0xa7cedd);
    score(hud,46,g->score);
    label(hud,77,112,"HI",0xa7cedd);
    score(hud,101,g->best);
    if (g->crashed) {
        box(hud,20,46,88,26,0x311c30,.98f);
        box(hud,20,46,88,1,0xffbd72,1);
        label(hud,45,54,"CRASH",0xffbd72);
    }
}
