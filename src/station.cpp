#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <DHT.h>
#include <SensirionI2cScd4x.h>
#include <GxEPD2_BW.h>
#include "network.h"
#include "button.h"
#include "epd_result.h"
#include "station_ui.h"
#include "history_store.h"

namespace {
constexpr int busy=6;
using Panel=GxEPD2_420_GDEY042T81;
GxEPD2_BW<Panel,Panel::HEIGHT> epd(Panel(10,13,5,busy));
SensirionI2cScd4x scd;
DHT dht(7,DHT22);
View view;
HistoryStore historyStore;
Canvas pending, shown;
SemaphoreHandle_t screenLock;
TaskHandle_t displayHandle;
QueueHandle_t measurements;
unsigned polls=0;
void observe(const void*){ ++polls; delay(1); }

bool refresh(bool clear, Rows r){
    if(digitalRead(busy))return false;
    polls=0;
    unsigned start=millis();
    if(clear)epd.epd2.clearScreen();
    else if(r.height==300)epd.display(false);
    else epd.displayWindow(0,r.y,400,r.height);
    unsigned elapsed=millis()-start;
    bool ok=classifyBusy(digitalRead(busy),polls)==BusyResult::complete && elapsed<10000;
    Serial.printf("EPD %s y=%d h=%d %ums %s\n",clear?"white":r.height==300?"full":"partial",
                  r.y,r.height,elapsed,ok?"OK":"STOP");
    if(ok && r.height && r.height<300)epd.powerOff();
    return ok;
}

void displayTask(void*){
    delay(1500);
    SPI.begin(12,-1,11,10);
    epd.epd2.selectSPI(SPI,SPISettings(1000000,MSBFIRST,SPI_MODE0));
    bool init=true;
    unsigned partials=0, failures=0;
    for(;;){
        if(init){
            epd.init(115200,true,20,false);
            epd.setRotation(2); // GxEPD2 also rotates displayWindow coordinates.
            epd.epd2.selectFastFullUpdate(false);
            epd.epd2.setBusyCallback(observe);
            delay(300);
            if(!refresh(true,{0,0})){
                if(++failures>=3) break;
                delay(12000);
                continue;
            }
            delay(2000);
        }
        unsigned flags=0;
        xTaskNotifyWait(0,UINT32_MAX,&flags,init?0:portMAX_DELAY);
        xSemaphoreTake(screenLock,portMAX_DELAY);
        Rows r=changedRows(pending,shown);
        if(init || (flags&2) || (r.height && partials>=30))r={0,300};
        if(r.height)shown=pending;
        xSemaphoreGive(screenLock);
        if(!r.height)continue;
        epd.fillScreen(GxEPD_WHITE);
        epd.drawBitmap(0,0,&shown.bits[0][0],400,300,GxEPD_BLACK);
        init=!refresh(false,r);
        if(init){
            if(++failures>=3)break;
            delay(12000);
        } else {
            failures=0;
            partials=r.height==300?0:partials+1;
            delay(150);
        }
    }
    Serial.println("EPD stopped after three attempts. Check power and BUSY, reset.");
    vTaskSuspend(nullptr);
}

void sensorTask(void*){
    Wire.begin(8,9,100000);
    Wire.setTimeOut(80);
    scd.begin(Wire,0x62);
    dht.begin();
    delay(1500);
    unsigned lastDht=0,lastAir=0,lastTry=0,lastPoll=0,lastSample=0;
    Sample air,climate;
    bool running=false;
    for(;;){
        unsigned now=millis();
        if(!lastSample || now-lastSample>=5000){
            lastSample=now;
            float t=dht.readTemperature(),h=dht.readHumidity();
            if(t>=-40 && t<=80 && h>=0 && h<=100){
                climate={0,int16_t(lroundf(t*10)),int16_t(lroundf(h*10))};
                lastDht=now;
            } else Serial.println("DHT22 read error GPIO7");
        }
        if(!running && (!lastTry || now-lastTry>=30000)){
            lastTry=now;
            if(scd.stopPeriodicMeasurement()) delay(550);
            int err=scd.startPeriodicMeasurement();
            running=!err;
            lastPoll=millis();
            Serial.printf("SCD40 start=%d\n",err);
        } else if(running && now-lastPoll>=1000){
            lastPoll=now;
            bool ready=false;
            int err=scd.getDataReadyStatus(ready);
            if(!err && ready){
                uint16_t ppm=0;
                float t=0,h=0;
                err=scd.readMeasurement(ppm,t,h);
                if(!err && ppm && t>=-45 && t<=130 && h>=0 && h<=100){
                    air={ppm,int16_t(lroundf(t*10)),int16_t(lroundf(h*10))};
                    lastAir=now;
                    Serial.printf("SCD40 ppm=%u T=%.2f RH=%.2f\n",ppm,t,h);
                }
            }
            if(err)Serial.printf("SCD40 read=%d\n",err);
            if(now-lastTry>=18000 && (!air.ppm || now-lastAir>=18000)){
                running=false;
                Serial.println("SCD40 timeout, will retry");
            }
        }
        if(now-lastAir>17000)air=Sample{};
        if(now-lastDht>17000)climate=Sample{};
        Sample pair[]={air,climate};
        xQueueOverwrite(measurements,pair);
        delay(100);
    }
}

void receiveWifi(){
    Credentials input{};
    static_assert(sizeof(input)==97,"USB setup packet size");
    Serial.println("EPAPER WIFI READY 97");
    Serial.setTimeout(3000);
    if(Serial.readBytes(reinterpret_cast<char*>(&input),sizeof(input))==sizeof(input)
       && input.ssid[0] && !input.ssid[32] && !input.password[63] && strlen(input.password)>=8)
        xQueueOverwrite(credentials,&input);
    else Serial.println("USB WiFi invalid");
    memset(&input,0,sizeof(input));
}

unsigned activity=0;
bool buttons(unsigned now){
    static Button keys[2];
    static bool combined=false,requested=false;
    static bool placeOpened=false;
    bool dirty=false;
    if(view.language==Language::Unset){
        for(int i=0;i<2;++i){
            bool down=keys[i].down;
            keys[i].update(!digitalRead(i+1),now);
            if(down && !keys[i].down && !keys[1-i].down && !combined)
                xTaskNotify(networkHandle,languageRequest(languageForKey(i)),eSetValueWithOverwrite);
        }
        if(keys[0].down && keys[1].down)combined=true;
        if(!keys[0].down && !keys[1].down)combined=false;
        return false;
    }
    for(int i=0;i<2;i++){
        bool down=keys[i].down;
        Event e=keys[i].update(!digitalRead(i+1),now);
        if(e==Event::hold && !combined){
            view.settings=false;
            view.nav.home();
            dirty=true;
        }
        if(down && !keys[i].down && !keys[i].held && !combined && !view.key[0]){
            if(view.settings)view.settings=false;
            else view.nav.tap(i+1);
            dirty=true;
        }
    }
    if(keys[0].down && keys[1].down){
        combined=true;
        if(!requested && now-keys[0].started>=5000 && now-keys[1].started>=5000){
            requested=true;
            view.settings=false;
            view.nav.home();
            xTaskNotify(networkHandle,2,eSetValueWithOverwrite);
            dirty=true;
        }
    }
    if(!combined && keys[1].down && now-keys[1].started>=5000 && !placeOpened){
        placeOpened=true;
        if(view.online && view.access.ip[0] && !view.key[0])view.settings=true;
        else xTaskNotify(networkHandle,1,eSetValueWithOverwrite);
        dirty=true;
    }
    if(!keys[0].down && !keys[1].down)combined=requested=placeOpened=false;
    if(dirty)activity=now;
    if((view.nav.page!=Home || view.settings) && now-activity>=90000){
        view.settings=false;
        view.nav.home();
        dirty=true;
    }
    return dirty;
}

void draw(bool full){
    xSemaphoreTake(screenLock,portMAX_DELAY);
    render(pending,view);
    xSemaphoreGive(screenLock);
    xTaskNotify(displayHandle,full?3:1,eSetBits);
}
void report(){
    Serial.printf("ePaper Weather Station up=%us heap=%u min=%u ppm=%d temp10=%d rh10=%d wifi=%d points=%d history=%d BUSY=%d lang=%u\n",
        millis()/1000,ESP.getFreeHeap(),ESP.getMinFreeHeap(),view.air.ppm,view.air.temp,view.air.rh,
        view.online,view.forecast.count,view.history.count,digitalRead(busy),unsigned(view.language));
}
} // namespace

void setup(){
    Serial.begin(115200);
    pinMode(1,INPUT_PULLUP);
    pinMode(2,INPUT_PULLUP);
    screenLock=xSemaphoreCreateMutex();
    measurements=xQueueCreate(1,2*sizeof(Sample));
    roomUpdates=xQueueCreate(1,sizeof(Sample));
    forecasts=xQueueCreate(1,sizeof(Forecast));
    networkUpdates=xQueueCreate(1,sizeof(Network));
    credentials=xQueueCreate(1,sizeof(Credentials));
    render(pending,view);
    if(!screenLock || !measurements || !roomUpdates || !forecasts || !networkUpdates || !credentials ||
       xTaskCreate(sensorTask,"sensors",6144,nullptr,1,nullptr)!=pdPASS ||
       xTaskCreate(displayTask,"paper",6144,nullptr,1,&displayHandle)!=pdPASS ||
       xTaskCreate(networkTask,"network",16384,nullptr,1,&networkHandle)!=pdPASS){
        for(;;){Serial.println("Allocation failed");delay(3000);}
    }
}

void loop(){
    static unsigned drawn=0,logged=0,reported=0;
    static bool first=true;
    unsigned now=millis();
    bool dirty=buttons(now);
    int cmd=Serial.read();
    if(cmd=='W'){receiveWifi();return;}
    if(cmd=='w') xTaskNotify(networkHandle,1,eSetValueWithOverwrite);
    if(cmd=='i' || now-reported>=30000){report();reported=now;}
    bool languageChanged=false;
    Network net;
    if(xQueueReceive(networkUpdates,&net,0)){
        languageChanged=view.language!=net.language;
        view.language=net.language;
        dirty |= languageChanged || view.online!=net.connected || strcmp(net.key,view.key)!=0 ||
                 view.offset!=net.place.offset || strcmp(view.label,net.place.label)!=0 ||
                 view.locationError!=net.locationError;
        if(view.key[0] && !net.key[0])view.nav.home();
        if(!net.connected || net.key[0])view.settings=false;
        dirty |= view.settings && strcmp(view.access.ip,net.access.ip)!=0;
        view.access=net.access;
        view.offset=net.place.offset;
        strcpy(view.label,net.place.label);
        view.locationError=net.locationError;
        view.online=net.connected;
        strcpy(view.key,net.key);
    }
    if(xQueueReceive(forecasts,&view.forecast,0))dirty=true;
    auto clockNow=time(nullptr);
    if(clockNow>1700000000){
        dirty |= clockNow/60!=view.now/60;
        view.now=clockNow;
    }
    Sample pair[2];
    if(xQueueReceive(measurements,pair,0)){
        view.fallback=pair[1].temp==missing && pair[0].temp!=missing;
        Sample next=view.fallback?pair[0]:pair[1];
        next.ppm=pair[0].ppm;
        dirty |= co2State(view.air.ppm)!=co2State(next.ppm)
              || (view.air.temp==missing)!=(next.temp==missing);
        view.air=next;
        xQueueOverwrite(roomUpdates,&next);
    }
    static int historyMinute=0;
    int minute=int(view.now/60);
    bool tick=minute && historyMinute && minute!=historyMinute;
    if(tick && minute>historyMinute){
        int gap=minute-historyMinute;
        for(int i=1;i<gap && i<History::capacity;++i)view.history.push(Sample{});
    }
    if((!logged && now>=10000) || tick || (!minute && now-logged>=60000)){
        logged=now;
        view.history.push(view.air);
        dirty=true;
    }
    if(minute && logged){
        if(!historyMinute){
            historyStore.begin(view.history,minute);
            dirty=true;
        }
        historyMinute=minute;
        if(tick || cmd=='h')historyStore.save(view.history,minute,cmd=='h');
    }
    if(first || dirty || cmd=='f' || now-drawn>=15000){
        draw(languageChanged || cmd=='f');
        first=false;
        drawn=now;
    }
    delay(10);
}
