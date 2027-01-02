#pragma once
#include "station_model.h"
#include "canvas.h"
#include "location.h"
#include "access.h"
#include "language.h"

struct View {
    Language language=Language::Unset;
    Navigation nav;
    Forecast forecast;
    History history;
    Sample air;
    bool online=false,fallback=false;
    int64_t now=0;
    int offset=0;
    char label[29]="Гринвич";
    bool locationError=false;
    char key[12]={};
    Access access;
    bool settings=false;
};
namespace ui {
constexpr auto L=Canvas::Left,C=Canvas::Center,R=Canvas::Right;
inline const char* weekday(int day,Language language){
    static const char* names[]={"ЧТ","ПТ","СБ","ВС","ПН","ВТ","СР"};
    static const char* en[]={"TH","FR","SA","SU","MO","TU","WE"};
    return (language==Language::English?en:names)[day%7];
}
inline const char* skyName(Sky sky,Language language){
    static const char* names[]={"--","Ясно","Переменно","Облачно","Дождь","Снег","Гроза","Туман"};
    static const char* en[]={"--","Clear","Partly cloudy","Cloudy","Rain","Snow","Storm","Fog"};
    return (language==Language::English?en:names)[sky];
}
inline void icon(Canvas& c,int x,int y,Sky sky){
    if(sky==Unknown){c.rect(x-4,y,9,2);return;}
    if(sky==Fog){
        for(int i=-1;i<=1;i++) c.rect(x-10+i*2,y+5*i,20,2);
        return;
    }
    if(sky==Clear || sky==Partly){
        int a=x-(sky==Partly?4:0),b=y-(sky==Partly?4:0);
        c.disk(a,b,5);
        for(int i=0;i<8;i++){
            int u=lround(8*cos(i*0.785398)),w=lround(8*sin(i*0.785398));
            c.disk(a+u,b+w,1);
        }
        if(sky==Clear)return;
    }
    if(sky==Rain || sky==Snow || sky==Storm)y-=3;
    if(sky==Partly){c.disk(x+2,y,9,false);y+=2;}
    c.disk(x-7,y+1,4);c.disk(x,y-1,6);c.disk(x+7,y+1,4);c.rect(x-7,y,14,6);
    if(sky==Rain || sky==Snow) for(int i=-6;i<=6;i+=6){
        if(sky==Rain)c.line(x+i,y+8,x+i-2,y+11);
        else c.disk(x+i,y+9,1);
    }
    if(sky==Storm){c.line(x+2,y+6,x-2,y+9);c.rect(x-2,y+9,5,1);c.line(x+2,y+9,x-2,y+13);}
}
inline void header(Canvas& c,const View& v,const char* title){
    Text tr{v.language};
    c.rect(0,0,400,29);
    c.text(10,4,f16,L,false,"%s",title);
    c.text(304,5,f14,R,false,"%s",v.online?"Wi-Fi":tr("Нет сети","Offline"));
    if(v.now)c.text(390,2,f19,R,false,"%02d:%02d",localHour(v.now/3600,v.offset),int(v.now/60)%60);
    else c.text(390,2,f19,R,false,"--:--");
}
inline void footer(Canvas& c,const char* left,const char* right){
    c.rect(10,277,380,1);
    c.text(10,280,f12,L,true,"%s",left);
    c.text(390,280,f12,R,true,"%s",right);
}
inline void room(Canvas& c,const View& v){
    Text tr{v.language};
    auto s=v.air;
    c.text(10,30,f12,L,true,"CO₂  /  ppm");
    if(s.ppm)c.text(7,39,s.ppm>9999?f30:f54,L,true,"%d",s.ppm);
    else c.text(10,40,f54,L,true,"--");
    const auto state=co2State(s.ppm);
    const bool alert=state==Ventilate || state==Urgent;
    if(alert)c.rect(9,101,175,23);
    c.text(14,state==Urgent?104:102,state==Urgent?f14:f16,L,!alert,"%s",state==NoReading?tr("Нет данных","No data"):
        state==NormalAir?tr("CO₂ в норме","CO₂ is fine"):state==Ventilate?tr("Пора проветрить","Air the room"):tr("Проветрить сейчас","Ventilate now"));
    c.rect(196,38,1,86);
    if(s.temp!=missing){
        c.disk(226,47,5); c.rect(221,47,11,17); c.disk(226,65,8);
        c.disk(226,47,3,false); c.rect(223,47,7,18,false); c.disk(226,65,6,false);
        c.rect(225,52,3,14); c.disk(226,65,4);
        c.rect(234,46,5,2); c.rect(234,52,4,2);
        c.disk(226,107,10);
        for(int i=0;i<18;i++){
            int r=i*3/5;
            c.rect(226-r,89+i,2*r+1,1);
        }
        c.disk(222,110,2,false);
        c.text(252,38,f30,L,true,"%.1f°",s.temp/10.);
        c.text(252,84,f30,L,true,"%.0f%%",s.rh/10.);
    } else c.text(212,64,f16,L,true,tr("Нет данных","No data"));
}
inline void week(Canvas& c,const View& v){
    Text tr{v.language};
    int now=v.now/3600;
    const auto& f=v.forecast;
    c.rect(10,132,380,1);
    if(!v.now || !f.at(now)){
        c.text(200,165,f19,C,true,"%s",!v.online?tr("Нет связи с Wi-Fi","Wi-Fi disconnected"):!v.now?tr("Сверяем время","Syncing time"):v.locationError?tr("Место не найдено","Location not found"):tr("Ждём прогноз","Waiting for forecast"));
        c.text(200,201,f14,C,true,"%s",v.label);
        return;
    }
    c.text(10,136,f12,L,true,"%s",v.now-f.fetched>7200?tr("ПРОГНОЗ УСТАРЕЛ","OUTDATED FORECAST"):tr("БЛИЖАЙШИЕ ЧАСЫ","NEXT HOURS"));
    c.text(390,136,f12,R,true,tr("Обновлено %02d:%02d","Updated %02d:%02d"),localHour(f.fetched/3600,v.offset),int(f.fetched/60)%60);
    for(int i=0;i<4;i++){
        int h=now+i*3;
        const Point* p=f.at(h);
        if(!p) continue;
        int x=10+96*i;
        c.text(x,161,f12,L,true,"%02d",localHour(h,v.offset));
        icon(c,x+33,167,p->sky);
        c.text(x+85,158,f14,R,true,"%d°",int(lround(p->temp/10.)));
        if(i)c.rect(x-6,157,1,21);
    }
    c.rect(10,186,380,1);
    for(int i=0;i<7;i++){
        int day=localDay(now,v.offset)+i,x=35+i*55;
        int lo=1000,hi=-1000,dist=100;
        Sky sky=Unknown;
        for(int j=0;j<f.count;j++){
            auto& p=f.points[j];
            if(localDay(p.hour,v.offset)!=day || p.hour<now) continue;
            if(p.temp<lo)lo=p.temp;
            if(p.temp>hi)hi=p.temp;
            int delta=abs(localHour(p.hour,v.offset)-13);
            if(delta<dist){dist=delta;sky=p.sky;}
        }
        if(i)c.rect(x-28,194,1,74);
        c.text(x,190,f12,C,true,"%s",weekday(day,v.language));
        if(dist==100)continue;
        icon(c,x,218,sky);
        c.text(x,230,f16,C,true,"%d°",int(lround(hi/10.)));
        c.text(x,251,f14,C,true,"%d°",int(lround(lo/10.)));
    }
}
inline void weather(Canvas& c,const View& v){
    Text tr{v.language};
    const int now=v.now/3600,day=localDay(now,v.offset)+v.nav.index;
    header(c,v,v.label);
    const auto& f=v.forecast;
    c.text(10,35,f19,L,true,"%s  %s",v.nav.index==0?tr("Сегодня","Today"):v.nav.index==1?tr("Завтра","Tomorrow"):tr("Прогноз","Forecast"),weekday(day,v.language));
    if(v.now-f.fetched>7200)c.text(390,40,f12,R,true,tr("Прогноз устарел","Forecast outdated"));
    else if(f.fetched)c.text(390,40,f12,R,true,tr("Обновлено %02d:%02d","Updated %02d:%02d"),localHour(f.fetched/3600,v.offset),int(f.fetched/60)%60);
    c.text(10,64,f12,L,true,tr("Время","Time"));
    c.text(218,64,f12,R,true,"°C");
    c.text(296,64,f12,R,true,tr("Ветер м/с","Wind m/s"));
    c.text(390,64,f12,R,true,tr("Осадки мм","Precip mm"));
    int rows=0;
    for(int i=0;i<f.count && rows<6;i++){
        const Point& p=f.points[i];
        if(p.hour<now || localDay(p.hour,v.offset)!=day)continue;
        int hour=localHour(p.hour,v.offset);
        int first=v.nav.index==0 ? localHour(now,v.offset) : 0;
        int stride=(24-first+5)/6;
        if(p.span==1 && (hour-first)%stride)continue;
        int y=83+rows++*31;
        c.rect(10,y,380,1);
        c.text(10,y+6,f14,L,true,"%02d:00",hour);
        icon(c,69,y+15,p.sky);
        c.text(86,y+7,f12,L,true,"%s",skyName(p.sky,v.language));
        c.text(218,y+5,f16,R,true,"%d°",int(lround(p.temp/10.)));
        c.text(295,y+6,f14,R,true,"%.1f",p.wind/10.);
        c.text(390,y+6,f14,R,true,tr("%.1f/%dч","%.1f/%dh"),p.rain/10.,p.span);
    }
    if(!rows)c.text(200,148,f16,C,true,tr("Нет прогноза на этот день","No forecast for this day"));
    footer(c,tr("2  Следующий день","2  Next day"),tr("Удержание 2 с  /  Главная","Hold 2 s  /  Home"));
}
inline int metric(Sample s,int i){
    return i==0 ? (s.ppm?s.ppm:missing) : i==1?s.temp:s.rh;
}
inline void graphs(Canvas& c,const View& v){
    Text tr{v.language};
    header(c,v,tr("ИСТОРИЯ  /  КОМНАТА","ROOM HISTORY"));
    int span=v.nav.index==0?180:v.nav.index==1?720:1440;
    if(v.nav.index==0 && v.history.count<=60)
        span=v.history.count<=15?15:v.history.count<=30?30:60;
    if(span<60)c.text(10,33,f14,L,true,tr("Последние %d мин","Last %d min"),span);
    else if(span==60)c.text(10,33,f14,L,true,tr("Последний час","Last hour"));
    else c.text(10,33,f14,L,true,tr("Последние %d ч","Last %d h"),span/60);
    c.text(390,33,f14,R,true,"%s",tr("Сейчас","Now"));
    int divisions=span<=180?3:4;
    for(int tick=0;tick<=divisions;tick++){
        int x=145+tick*243/divisions;
        int back=span-tick*span/divisions;
        for(int y=58;y<248;y+=4)c.pixel(x,y);
        int anchor=tick==divisions ? 394 : x;
        auto align=tick==divisions ? R : C;
        if(v.now){
            auto time=v.now-back*60;
            c.text(anchor,255,f12,align,true,"%02d:%02d",localHour(time/3600,v.offset),int(time/60)%60);
        }
        else if(back && back%60)c.text(anchor,255,f12,align,true,tr("-%dм","-%dm"),back);
        else if(back)c.text(anchor,255,f12,align,true,tr("-%dч","-%dh"),back/60);
        else c.text(anchor,255,f12,align,true,tr("сейчас","now"));
    }
    for(int i=0;i<3;i++){
        int top=53+i*66;
        c.rect(10,top,380,1);
        c.text(10,top+7,f14,L,true,"%s",i==0?"CO₂ ppm":i==1?tr("Темп. °C","Temp. °C"):tr("Влаж. %","RH %"));
        int cur=metric(v.air,i);
        if(cur!=missing)c.text(10,top+29,f19,L,true,i?"%.1f":"%.0f",cur/(i?10.:1.));
        int lo=100000,hi=-100000;
        for(int j=0;j<span;j++){
            int m=metric(v.history.ago(j),i);
            if(m==missing)continue;
            if(m<lo)lo=m;
            if(m>hi)hi=m;
        }
        if(lo>hi){c.text(235,top+25,f14,C,true,tr("Собираем данные","Collecting data"));continue;}
        c.text(137,top+4,f12,R,true,i?"%.1f":"%.0f",hi/(i?10.:1.));
        c.text(137,top+49,f12,R,true,i?"%.1f":"%.0f",lo/(i?10.:1.));
        for(int x=145;x<=389;x+=5)c.pixel(x,top+35);
        int px=-1,py=0;
        for(int j=span-1;j>=0;j--){
            int val=metric(v.history.ago(j),i);
            if(val==missing){px=-1;continue;}
            int x=388-j*243/(span-1);
            int y=top+(hi==lo?35:60-(val-lo)*50/(hi-lo));
            if(px>=0){c.line(px,py,x,y);c.line(px,py+1,x,y+1);}
            else c.disk(x,y,1);
            px=x;py=y;
        }
    }
    footer(c,tr("1  Масштаб","1  Range"),tr("Удержание 2 с  /  Главная","Hold 2 s  /  Home"));
}
} // namespace ui
inline void render(Canvas& c,const View& v){
    Text tr{v.language};
    using namespace ui;
    memset(c.bits,0,sizeof(c.bits));
    c.clipped=false;
    if(v.language==Language::Unset){
        c.text(200,68,f19,C,true,"Choose your language");
        c.text(200,109,f19,C,true,"Выберите язык");
        c.rect(10,241,380,1);
        c.rect(199,250,1,39);
        c.text(100,256,f19,C,true,"English");
        c.text(300,256,f19,C,true,"Русский");
        return;
    }
    if(*v.key){
        header(c,v,tr("НАСТРОЙКА WI-FI","WI-FI SETUP"));
        c.text(200,51,f16,C,true,tr("Подключись с телефона к сети","On your phone, connect to"));
        c.text(200,82,f19,C,true,"%s",stationName);
        c.text(200,123,f14,C,true,tr("Временный пароль","Temporary password"));
        c.text(200,144,f30,C,true,"%s",v.key);
        c.text(200,200,f14,C,true,tr("Открой в браузере","Open in your browser"));
        c.text(200,223,f19,C,true,"192.168.4.1");
        footer(c,tr("Wi-Fi 2.4 ГГц","2.4 GHz Wi-Fi"),tr("До 10 минут","Up to 10 minutes"));
    } else if(v.settings){
        header(c,v,tr("НАСТРОЙКИ","SETTINGS"));
        const auto& a=v.access;
        int step=a.size>29 ? 4 : 5;
        int x0=98-a.size*step/2,y0=144-a.size*step/2;
        for(int y=0;y<a.size;y++)for(int x=0;x<a.size;x++)
            if(a.dark(x,y))c.rect(x0+x*step,y0+y*step,step,step);
        c.text(195,52,f16,L,true,tr("В одной сети Wi-Fi","On the same Wi-Fi"));
        c.text(195,86,f14,L,true,tr("Адрес в браузере","Browser address"));
        c.text(195,106,f16,L,true,"%s:%d",a.ip,stationPort);
        c.text(195,146,f14,L,true,tr("Код входа","Access code"));
        c.text(195,165,f24,L,true,"%s",a.pin);
        c.text(200,238,f14,C,true,"%s",a.size?tr("Сканируйте QR или введите адрес и код","Scan QR or enter the address and code"):tr("Введите адрес и код в браузере","Enter the address and code in your browser"));
        footer(c,tr("Любая кнопка  /  Назад","Either key  /  Back"),tr("Обе 5 с  /  Сброс Wi-Fi","Both 5 s  /  Reset Wi-Fi"));
    } else if(v.nav.page==Graphs)graphs(c,v);
    else if(v.nav.page==Weather)weather(c,v);
    else {
        header(c,v,v.label);
        room(c,v);
        week(c,v);
        footer(c,tr("1  Графики","1  Graphs"),tr("2  Прогноз","2  Forecast"));
    }
}
