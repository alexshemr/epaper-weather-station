#include "station_ui.h"
#include "forecast_reader.h"
#include <assert.h>
struct Source {
    FILE* file;
    int read(){return fgetc(file);}
    size_t readBytes(char *dst,size_t n){return fread(dst,1,n,file);}
};
void save(const char* name,View& v){
    Canvas c;
    render(c,v);
    char path[80];
    snprintf(path,sizeof(path),".pio/%s%s.pbm",v.language==Language::English?"en-":"",name);
    FILE* out=fopen(path,"wb");
    assert(out);
    fprintf(out,"P4\n400 300\n");
    fwrite(c.bits,1,sizeof(c.bits),out);
    fclose(out);
    assert(!c.clipped);
}
void screens(Language language){
    View v;
    v.language=language;
    if(language==Language::English)strcpy(v.label,"Greenwich");
    save("offline",v);
    Source s{fopen(".pio/met.json","rb")};
    assert(s.file && readSeries(s,v.forecast));
    fclose(s.file);
    v.now=v.forecast.fetched=int64_t(v.forecast.points[0].hour)*3600+720;
    v.online=true;
    v.air={1128,236,415};
    save("home",v);
    v.air.ppm=820;save("normal",v);
    v.air.ppm=2100;save("urgent",v);
    v.air.ppm=1128;
    v.nav.tap(2);
    for(int i=0;i<7;i++){
        v.nav.index=i;
        char buf[12]; snprintf(buf,sizeof(buf),"weather%d",i);save(buf,v);
    }
    v.nav.tap(1);
    save("empty",v);
    for(int i=0;i<8;i++)v.history.push({600+i*5,int16_t(220+i),int16_t(450-i)});
    save("short",v);
    for(int i=0;i<10;i++)v.history.push({});
    for(int i=0;i<5;i++)v.history.push({620+i,int16_t(235-i),int16_t(440+i)});
    save("gap",v);
    for(int i=0;i<1440;i++) v.history.push({int(810+290*sin(i*.043)+120*sin(i*.15)),int16_t(230+13*cos(i*.049)),int16_t(420+23*sin(i*.06))});
    save("graphs",v);
    v.nav.index=1; save("halfday",v);
    v.nav.index=2; save("day",v);
    auto date=v.now;
    v.now=0;save("relative",v);v.now=date;
    strcpy(v.key,"12345678");
    save("wifi",v);
    v.key[0]=0;
    strcpy(v.access.ip,"192.0.2.123");
    strcpy(v.access.pin,"12345678");
    char link[64];
    v.access.link(link,sizeof(link));
    assert(!strcmp(link,"http://192.0.2.123:80/#12345678"));
    FILE* qr=fopen(".pio/qr.raw","rb");
    assert(qr);
    int size=fgetc(qr);
    v.access.size=size;
    for(int y=0;y<size;y++)for(int x=0;x<size;x++)v.access.set(x,y,fgetc(qr)==0);
    fclose(qr);
    v.settings=true;
    save("lan",v);
    v.settings=false;
    v.key[0]=0;v.nav.home();
    v.air={65535,-400,1000};v.fallback=true;v.online=false;save("extreme",v);
    Canvas a,b;assert(changedRows(a,b).height==0);
    a.pixel(9,10);a.pixel(20,34);
    auto r=changedRows(a,b);
    assert(r.y==10 && r.height==25 && 300-r.y-r.height==265);
    puts("screens OK");
}

int main(){
    View v;
    save("choose",v);
    assert(languageForKey(0)==Language::English);
    assert(languageForKey(1)==Language::Russian);
    assert(requestedLanguage(1)==Language::Unset && requestedLanguage(2)==Language::Unset);
    assert(requestedLanguage(languageRequest(Language::English))==Language::English);
    assert(requestedLanguage(languageRequest(Language::Russian))==Language::Russian);
    screens(Language::Russian);
    screens(Language::English);
}
