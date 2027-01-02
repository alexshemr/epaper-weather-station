#pragma once
#include "history_backup.h"
#include <LittleFS.h>
#include <esp_partition.h>

class HistoryStore {
    HistoryBackup backup;
    int slot=0;
    bool mounted=false;
    int checkpoint=0;

    // Never auto-format an unreadable filesystem containing other data.
    bool blank() const {
        auto part=esp_partition_find_first(ESP_PARTITION_TYPE_DATA,ESP_PARTITION_SUBTYPE_DATA_SPIFFS,"history");
        if(!part)return false;
        uint8_t bytes[512];
        for(size_t i=0;i<part->size;i+=sizeof(bytes)){
            if(esp_partition_read(part,i,bytes,sizeof(bytes))!=ESP_OK)return false;
            for(auto b:bytes)if(b!=0xff)return false;
        }
        return true;
    }
    const char* path(int index) const {return index?"/room-b.bin":"/room-a.bin";}
    bool read(int index){
        if(!LittleFS.exists(path(index)))return false;
        auto file=LittleFS.open(path(index),"r");
        return file && file.size()==sizeof(backup) &&
            file.read(reinterpret_cast<uint8_t*>(&backup),sizeof(backup))==sizeof(backup) && backup.valid();
    }
public:
    void begin(History& history,int minute){
        mounted=LittleFS.begin(blank(),"/history",3,"history");
        if(!mounted){
            Serial.println("History storage unavailable, using RAM");
            return;
        }
        int newest=0;
        for(int i=0;i<2;++i){
            if(read(i) && backup.minute<=minute && backup.minute>newest){
                slot=i;
                newest=backup.minute;
            }
        }
        if(newest && read(slot)){
            backup.restore(history,minute);
            Serial.printf("History restored slots=%d age=%d min\n",history.count,minute-newest);
        }
        checkpoint=minute;
    }
    void save(const History& history,int minute,bool force){
        if(!mounted || !history.count)return;
        if(!force && !HistoryBackup::due(checkpoint,minute))return;
        backup.capture(history,minute);
        auto file=LittleFS.open(path(1-slot),"w");
        bool ok=file && file.write(reinterpret_cast<const uint8_t*>(&backup),sizeof(backup))==sizeof(backup);
        file.close();
        if(ok && read(1-slot) && backup.minute==minute){
            slot=1-slot;
            checkpoint=minute;
            Serial.printf("History saved slots=%d\n",history.count);
        }else Serial.println("History write failed");
    }
};
