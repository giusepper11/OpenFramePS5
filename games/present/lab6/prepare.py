"""Apply to a fresh, private source staging tree only, before packaging."""
from pathlib import Path
from shutil import copyfile
import sys
p=Path(sys.argv[1])/'games'/'present'
direct="--import" in sys.argv[2:]
short="--smoke" in sys.argv[2:]
def change(name,*pairs):
    f=p/name
    text=f.read_text()
    for a,b in pairs:
        if a not in text: raise SystemExit("unexpected source: "+a)
        text=text.replace(a,b)
    f.write_text(text)
copyfile(Path(__file__).with_name("avenue.h"),p/"avenue.h")
change('lab.h',('LAB_PAIRS=120','LAB_PAIRS=1800'),('"HANGAR RT"','"AVENUE 3D"'))
change('shared5.c',('surface5b','surface6'),('39175','39176'),('0x35465242','0x36465242'),
('SURFACE=5','SURFACE=6'),('#ifndef BR_PRODUCER\nstatic uint64_t clock_us','static uint64_t clock_us'),('static void delay(unsigned us)','#ifndef BR_PRODUCER\nstatic void delay(unsigned us)'),
('static int serve(void)','#include "avenue.h"\nstatic unsigned render_times[BR_COUNT];\nstatic int serve(void)'),
('''        for (unsigned i=0;i<LAB_W*LAB_H;i++)
            p[i]=0xff000000u|((i+n*13u)&255)|(((i/LAB_W+n*3)&255)<<8)|
                 (((i%LAB_W/8+n*7)&255)<<16);''','''        uint64_t start=clock_us();
        avenue(p,n-1);
        render_times[n-1]=(unsigned)(clock_us()-start);'''),
('    return fclose(out) || !ok;', '''    if (ok) {
        for(unsigned i=1;i<BR_COUNT;i++){
            unsigned x=render_times[i],k=i;
            while(k && render_times[k-1]>x){render_times[k]=render_times[k-1];--k;}
            render_times[k]=x;
        }
        fprintf(out,"cpu_us p50=%u p95=%u p99=%u max=%u\\n",render_times[BR_COUNT/2],
            render_times[(95*BR_COUNT+99)/100-1],render_times[(99*BR_COUNT+99)/100-1],render_times[BR_COUNT-1]);
    }
    return fclose(out) || !ok;'''))
change('app.c',('build=7 ','build=6A '),('surface=5','surface=6'),('if (route<0) result=0;', 'if (route<=0) result=0;'),
('uint32_t mid_time[LAB_PAIRS];','uint32_t mid_time[LAB_PAIRS], request_mid[LAB_PAIRS], ready_mid[LAB_PAIRS];'),
('if (!i) m->start=shown;', '''if (f.kind==MID) {
            unsigned j=m->counts[MID];
            m->ready_mid[j]=(uint32_t)(shown-p->produced[f.b]);
            m->request_mid[j]=m->ready_mid[j]+p->render[f.b];
        }
        if (!i) m->start=shown;'''),
('/* After MID, start the next input 3 ms before the next REAL flip. */','/* Allow time for independent rendering and the read-only copy. */'),
('i?13683:0','i?7500:0'),
('    unsigned p95=lab_percentile', '''    if (m->counts[MID]) {
        unsigned k=m->counts[MID];
        LOG("mid_us p50=%u p99=%u max=%u ready_to_mid50=%u ready_to_mid95=%u request_to_mid50=%u request_to_mid95=%u\\n",
            lab_percentile(m->mid_time,k,50),lab_percentile(m->mid_time,k,99),lab_percentile(m->mid_time,k,100),
            lab_percentile(m->ready_mid,k,50),lab_percentile(m->ready_mid,k,95),
            lab_percentile(m->request_mid,k,50),lab_percentile(m->request_mid,k,95));
    }
    unsigned p95=lab_percentile'''),
('    summary(&m,','    summary(&m,'),('    unsigned p99=lab_percentile','    unsigned p99=lab_percentile'))
change('test_shared5.c',('#include "bridge.h"','#include "bridge.h"\n#include "avenue.h"\n#include <string.h>\nstatic uint32_t reference[LAB_W*LAB_H];'),
('''        for (unsigned i=0;i<LAB_W*LAB_H;i++) {
            unsigned b=(i+13*n)%256,g=(i/LAB_W+3*n)%256,r=(i%LAB_W/8+7*n)%256;
            CHECK(frame[id%2][i]==0xff000000u+(r<<16)+(g<<8)+b);
        }''','''        avenue(reference,id);
        CHECK(!memcmp(reference,frame[id%2],sizeof reference));'''),
('CHECK(bridge_signature(frame[0])==0x39618f35u);','CHECK(bridge_signature(frame[0])!=bridge_signature(frame[1]));'))
change('check_shared5.sh',('surface5b','surface6'),('timeout 15','timeout 120'),('timeout 50','timeout 150'))
if direct:
    change('shared5.c',('surface6-producer.txt','surface6b-producer.txt'))
    change('lab.h',('#define OF_PRESENT_LAB_H','#define OF_PRESENT_LAB_H\n#define LAB_IMPORT6 1'))
    change('app.c',('build=6A ','build=6B '))
if short:
    change('lab.h',('LAB_PAIRS=1800','LAB_PAIRS=2'))
    change('shared5.c',('n==1?45000:n>BR_COUNT?10000:3000','120000'))
