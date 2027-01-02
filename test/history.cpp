#include "history_backup.h"
#include <assert.h>
#include <stdio.h>

int main(){
    History old,live;
    for(int i=1;i<=1500;i++)old.push({i,225,475});
    HistoryBackup b;
    b.capture(old,10000);
    assert(b.valid());
    assert(!HistoryBackup::due(10000,10014) && HistoryBackup::due(10000,10015));
    live.push({601,210,500});
    live.push({602,211,501});
    b.restore(live,10005);
    assert(live.count==1440 && live.ago(0).ppm==602 && live.ago(1).ppm==601);
    assert(!live.ago(2).ppm && live.ago(4).temp==missing);
    assert(live.ago(5).ppm==1500 && live.ago(1439).ppm==66);
    History expired;
    b.restore(expired,11440);
    assert(!expired.count);
    History same;
    same.push({700,200,300});
    b.restore(same,10000);
    assert(same.ago(0).ppm==700 && same.ago(1).ppm==1499);
    b.samples[10].ppm++;
    assert(!b.valid());
    b.capture(same,10001);
    b.count=2000;
    assert(!b.valid());
    History running;
    int writes=0,checkpoint=10000;
    for(int t=10001;t<=10000+2*1440;t++){
        running.push({t,230,450});
        if(HistoryBackup::due(checkpoint,t)){
            b.capture(running,t);
            assert(b.valid());
            checkpoint=t;
            ++writes;
        }
    }
    assert(writes==192);
    History reboot;
    reboot.push({12900,241,507});
    b.restore(reboot,12900);
    assert(reboot.ago(0).ppm==12900 && reboot.ago(19).ppm==0);
    assert(reboot.ago(20).ppm==12880 && reboot.ago(1439).ppm==11461);
    reboot.push({12901,240,507});
    assert(reboot.ago(21).ppm==12880 && reboot.ago(1439).ppm==11462);
    puts("History OK");
}
