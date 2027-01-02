#pragma once
#include "station_model.h"
#include <stddef.h>

// UTC minute of the newest sample. Store newest first, independent of ring position.
struct HistoryBackup {
    uint32_t version=1;
    int32_t minute=0;
    int32_t count=0;
    Sample samples[History::capacity];
    uint32_t crc=0;

    uint32_t checksum() const {
        auto bytes=reinterpret_cast<const uint8_t*>(this);
        uint32_t sum=~0u;
        for(size_t i=0;i<offsetof(HistoryBackup,crc);++i){
            sum^=bytes[i];
            for(int j=0;j<8;++j)sum=(sum>>1)^((sum&1)?0xedb88320u:0);
        }
        return ~sum;
    }
    bool valid() const {
        return version==1 && minute>0 && count>0 && count<=History::capacity && crc==checksum();
    }
    static bool due(int last,int now){return now>=last && now-last>=15;}
    void capture(const History& h,int now){
        version=1;
        minute=now;
        count=h.count;
        for(int i=0;i<History::capacity;++i)samples[i]=h.ago(i);
        crc=checksum();
    }
    void restore(History& h,int now) const {
        if(now<minute || now-minute>=History::capacity)return;
        // Never overwrite readings collected while waiting for the clock.
        int gap=now-minute;
        for(int age=h.count;age<History::capacity && age<gap+count;++age){
            h.data[(h.next+History::capacity-1-age)%History::capacity]=age<gap?Sample{}:samples[age-gap];
            h.count=age+1;
        }
    }
};
static_assert(sizeof(HistoryBackup)==11536,"Change snapshot version when changing layout");
