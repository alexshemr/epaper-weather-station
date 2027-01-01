#include "network.h"
#include "forecast_reader.h"
#include <Preferences.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <esp_wifi.h>
#include <qrcode.h>

QueueHandle_t networkUpdates,credentials,forecasts,roomUpdates;
TaskHandle_t networkHandle;
extern const char roots[] asm("_binary_met_roots_pem_start");
extern const char geoRoots[] asm("_binary_location_roots_pem_start");
extern const char setupHtml[] asm("_binary_setup_html_start");

namespace {
Network state;
Preferences settings;
WebServer web(stationPort);
DNSServer dns;
uint32_t opened=0,lastAttempt=0,retry=0;
bool saved=false,hasWifi=false,lookedUp=false;
Credentials submitted{};
String token;

bool store(const Location& p){
    return settings.putBytes("place",&p,sizeof(p))==sizeof(p);
}
void reply(int status,const char* text){
    web.sendHeader("Cache-Control","no-store");
    web.send(status,"text/plain; charset=utf-8",text);
}

enum class Request { Forecast, Resolve, Search };
// Only the worker touches transfer between notification and completion.
struct Transfer {
    Request kind;
    Language language;
    Location place;
    Forecast forecast;
    String query,results;
    bool ok;
} transfer;
TaskHandle_t worker;
SemaphoreHandle_t complete;
bool busy=false;
unsigned lastSearch=0;
String lastQuery,lastResults;
Forecast publishedForecast;
bool ready(){return state.connected && time(nullptr)>1700000000;}
void submit(Request kind,const String& query=""){
    transfer.language=state.language;
    transfer.kind=kind;
    transfer.place=state.place;
    transfer.query=query;
    transfer.results="";
    busy=true;
    xTaskNotifyGive(worker);
}

void copyQr(esp_qrcode_handle_t qr){
    Access& a=state.access;
    int side=esp_qrcode_get_size(qr);
    if(side>Access::maxSide)return;
    a.size=side;
    for(int y=0;y<side;y++)for(int x=0;x<side;x++)
        a.set(x,y,esp_qrcode_get_module(qr,x,y));
}
void rotateAccess(){
    state.access=Access{};
    char nonce[33];
    uint8_t bytes[16];
    esp_fill_random(bytes,sizeof(bytes));
    for(int i=0;i<16;++i){
        uint8_t c=bytes[i];
        const char* hex="0123456789abcdef";
        nonce[2*i]=hex[c>>4];nonce[2*i+1]=hex[c&15];
    }
    nonce[32]=0;
    token=nonce;
    if(!state.connected)return;
    auto& a=state.access;
    WiFi.localIP().toString().toCharArray(a.ip,sizeof(a.ip));
    snprintf(a.pin,sizeof(a.pin),"%08lu",(unsigned long)(esp_random()%100000000));
    char link[64];
    a.link(link,sizeof(link));
    esp_qrcode_config_t cfg={copyQr,4,ESP_QRCODE_ECC_MED};
    if(esp_qrcode_generate(&cfg,link)!=ESP_OK)Serial.println("QR unavailable, use IP");
    Serial.printf("%s http://%s:%d/\n",stationName,a.ip,stationPort);
}
bool viaAP(){
    return state.key[0] && web.client().localIP()==WiFi.softAPIP() &&
           web.client().remoteIP()[0]==192 && web.client().remoteIP()[1]==168 &&
           web.client().remoteIP()[2]==4;
}
void json(JsonDocument& doc){
    String body;
    serializeJson(doc,body);
    web.sendHeader("Cache-Control","no-store");
    web.send(200,"application/json",body);
}
bool authorized(){
    if(token.length() && web.arg("token")==token)return true;
    reply(403,Text{state.language}("Нужен код с экрана","Enter the code on the display"));
    return false;
}
void auth(){
    static unsigned failed=0;
    if(!viaAP()){
        if(failed && millis()-failed<1500 && web.arg("pin").length())
            return reply(429,Text{state.language}("Повторите через две секунды.","Try again in two seconds."));
        if(!state.connected || !state.access.pin[0] || web.arg("pin")!=state.access.pin){
            if(web.arg("pin").length())failed=millis();
            return reply(403,Text{state.language}("Нужен код с экрана","Enter the code on the display"));
        }
        failed=0;
    }
    JsonDocument doc;
    doc["token"]=token;
    json(doc);
}
void form(){
    web.sendHeader("Cache-Control","no-store");
    web.sendHeader("X-Frame-Options","DENY");
    web.sendHeader("Content-Security-Policy","default-src 'self'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; frame-ancestors 'none'; base-uri 'none'");
    web.send_P(200,"text/html; charset=utf-8",setupHtml);
}
bool defaultPlace=true;
void applyLanguage(Language lang){
    state.language=lang;
    if(defaultPlace)strcpy(state.place.label,Text{lang}("Гринвич","Greenwich"));
}
bool setLanguage(Language lang){
    if(lang==state.language)return true;
    if(settings.putUChar("language",uint8_t(lang))!=1)return false;
    applyLanguage(lang);
    lastQuery="";
    return true;
}
void language(){
    if(web.method()==HTTP_POST){
        if(!authorized())return;
        String code=web.arg("language");
        if(code!="en" && code!="ru")return reply(400,"en / ru");
        if(!setLanguage(code=="ru"?Language::Russian:Language::English))
            return reply(500,Text{state.language}("Ошибка сохранения","Could not save language"));
    }
    JsonDocument doc;
    doc["language"]=state.language==Language::Russian?"ru":"en";
    json(doc);
}
void status(){
    if(!authorized())return;
    JsonDocument doc;
    auto& p=state.place;
    doc["online"]=state.connected;
    doc["ssid"]=state.connected?WiFi.SSID():String("");
    doc["hasWifi"]=hasWifi;
    doc["zone"]=p.offset;
    doc["label"]=p.label;
    doc["ready"]=ready();
    auto now=time(nullptr);
    auto current=publishedForecast.at(now/3600);
    bool fresh=current && now-publishedForecast.fetched<7200;
    doc["forecast"]=fresh;
    if(fresh){
        doc["outside"]=current->temp/10.;
        doc["wind"]=current->wind/10.;
    }
    if(p.pending)doc["point"]=state.locationError?Text{state.language}("место не найдено","Location not found"):Text{state.language}("ожидает поиска","Search pending");
    else doc["point"]=String(p.lat/10000.,4)+", "+String(p.lon/10000.,4);
    Sample sample;
    if(xQueuePeek(roomUpdates,&sample,0)){
        doc["ppm"]=sample.ppm;
        if(sample.temp!=missing){
            doc["temp"]=sample.temp/10.;
            doc["rh"]=sample.rh/10.;
        }
    }
    json(doc);
}
void scan(){
    if(!authorized())return;
    static unsigned started=0;
    int n=WiFi.scanComplete();
    if(web.arg("start")=="1" && n!=WIFI_SCAN_RUNNING &&
       (!started || millis()-started>=5000 || n==WIFI_SCAN_FAILED)){
        started=millis();
        n=WiFi.scanNetworks(true,false,false,180);
    }
    if(n==WIFI_SCAN_RUNNING)return reply(202,"");
    if(n<0)return reply(503,Text{state.language}("Поиск Wi-Fi недоступен","Wi-Fi scan unavailable"));
    JsonDocument doc;
    auto list=doc.to<JsonArray>();
    for(int i=0;i<n && i<64;++i){
        String ssid=WiFi.SSID(i);
        if(!ssid.length())continue;
        JsonObject row=list.add<JsonObject>();
        row["name"]=ssid;
        row["rssi"]=WiFi.RSSI(i);
    }
    json(doc);
}
void search(){
    if(!authorized())return;
    String q=web.arg("q");
    q.trim();
    if(q.length()<3 || q.length()>160)return reply(400,Text{state.language}("Проверьте запрос","Check your search"));
    if(!ready())return reply(503,Text{state.language}("Нет интернета или времени","Waiting for internet or time sync"));
    if(q==lastQuery && millis()-lastSearch<30000){
        if(!lastResults.length())return reply(503,Text{state.language}("Сервис недоступен","Service unavailable"));
        web.sendHeader("Cache-Control","no-store");
        return web.send(200,"application/json",lastResults);
    }
    if(!busy && (!lastSearch || millis()-lastSearch>=1200))submit(Request::Search,q);
    reply(202,"");
}

bool parseForm(Location& p){
    String zone=web.arg("zone");
    char* end=nullptr;
    long offset=strtol(zone.c_str(),&end,10);
    if(!zone.length() || *end || offset < -12 || offset>14)return false;
    p.offset=offset;
    String mode=web.arg("mode");
    String label=web.arg("label");
    label.trim();
    if(!validLabel(label.c_str()))return false;
    label.toCharArray(p.label,sizeof(p.label));
    if(mode=="keep")return true;
    if(mode=="coords"){
        p.address[0]=0;
        return coordinates(web.arg("pair").c_str(),p);
    }
    String address=web.arg("address");
    address.trim();
    if(mode!="address" || !address.length() || address.length()>=sizeof(p.address))return false;
    if(address!=p.address)p.pending=true;
    address.toCharArray(p.address,sizeof(p.address));
    return true;
}
void saveForm(){
    if(!authorized())return;
    String ssid=web.arg("ssid"),pw=web.arg("pass");
    if(ssid.length()>32 || (!ssid.length() && (!hasWifi || pw.length())) ||
       (ssid.length() && (pw.length()<8 || pw.length()>63)))
        return reply(400,Text{state.language}("Проверьте название сети и пароль. Вернитесь назад.","Check the Wi-Fi name and password."));
    Location p=state.place;
    if(!parseForm(p))return reply(400,Text{state.language}("Проверьте адрес, подпись, часовой пояс и координаты. Вернитесь назад.","Check location, display title, time zone and coordinates."));
    if(!store(p))return reply(500,Text{state.language}("Не удалось записать настройки.","Could not save settings."));
    if(!sameForecastPoint(p,state.place)){
        publishedForecast.count=0;
        publishedForecast.fetched=0;
        xQueueOverwrite(forecasts,&publishedForecast);
        lastAttempt=0;
    }
    state.place=p;
    defaultPlace=false;
    state.locationError=lookedUp=false;
    ssid.toCharArray(submitted.ssid,sizeof(submitted.ssid));
    pw.toCharArray(submitted.password,sizeof(submitted.password));
    saved=true;
    web.send(200,"application/json","{\"ok\":true}");
}
void closePortal(){
    if(!*state.key)return;
    dns.stop();

    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    state.key[0]=0;

}
void openPortal(){
    closePortal();
    WiFi.mode(WIFI_AP_STA);
    snprintf(state.key,sizeof(state.key),"%08lu",(unsigned long)(esp_random()%100000000));
    if(!WiFi.softAP(stationName,state.key)){
        state.key[0]=0;
        Serial.println("AP start failed");
        return;
    }
    dns.start(53,"*",WiFi.softAPIP());

    opened=millis();
}
void connectWifi(const Credentials& input){
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(false,false);
    bool ok=esp_wifi_set_storage(WIFI_STORAGE_FLASH)==ESP_OK &&
            WiFi.begin(input.ssid,input.password)!=WL_CONNECT_FAILED;
    hasWifi=ok;
    Serial.println(ok?"USB WiFi accepted":"USB WiFi failed");
}

String encodeQuery(const char* s){
    String out;
    while(*s){
        unsigned char c=*s++;
        if(isalnum(c))out+=char(c);
        else {char esc[4];snprintf(esc,sizeof(esc),"%%%02X",c);out+=esc;}
    }
    return out;
}
// Keep TLS reads bounded and avoid a socket call for each JSON character.
struct Reader {
    WiFiClient& src;
    int remaining;
    uint8_t bytes[1024];
    size_t pos=0,used=0,total=0;
    bool truncated=false;
    int read(){
        if(pos==used){
            if(!remaining)return -1;
            size_t wanted=remaining<0 ? sizeof(bytes) : std::min(sizeof(bytes),size_t(remaining));
            unsigned started=millis();
            for(;;){
                int n=src.read(bytes,wanted);
                if(n>0){used=size_t(n);break;}
                if(!src.connected() || millis()-started>=12000){
                    truncated=remaining>0;
                    return -1;
                }
                delay(2);
            }
            if(remaining>0)remaining-=used;
            pos=0;
        }
        ++total;
        return bytes[pos++];
    }
    size_t readBytes(char* dst,size_t n){
        size_t count=0;
        while(count<n){
            int c=read();
            if(c<0)break;
            dst[count++]=char(c);
        }
        return count;
    }
};

bool receivePlaces(Reader& input){
    JsonDocument doc,filter;
    auto match=filter["features"][0].to<JsonObject>();
    match["geometry"]["coordinates"]=true;
    for(const char* field:{"name","street","housenumber","city","state","country"})
        match["properties"][field]=true;
    if(deserializeJson(doc,input,DeserializationOption::Filter(filter)))return false;
    JsonDocument result;
    auto list=result.to<JsonArray>();
    for(JsonObjectConst feature:doc["features"].as<JsonArrayConst>()){
        auto xy=feature["geometry"]["coordinates"];
        Location p=transfer.place;
        if(!xy[0].is<double>() || !xy[1].is<double>() || !setCoordinates(xy[1],xy[0],p))continue;
        if(transfer.kind==Request::Resolve){
            transfer.place=p;
            return true;
        }
        auto props=feature["properties"];
        String title;
        for(const char* field:{"name","street","housenumber","city","state","country"}){
            const char* part=props[field] | "";
            if(!*part || title.indexOf(part)>=0)continue;
            if(title.length())title+=", ";
            title+=part;
        }
        JsonObject candidate=list.add<JsonObject>();
        candidate["title"]=title.length()?title:String(Text{transfer.language}("Точка","Location"));
        candidate["lat"]=p.lat/10000.;
        candidate["lon"]=p.lon/10000.;
    }
    if(transfer.kind==Request::Resolve)return false;
    serializeJson(result,transfer.results);
    return !result.overflowed();
}
bool download(bool& truncated){
    truncated=false;
    bool location=transfer.kind!=Request::Forecast;
    String url;
    if(location){
        url="https://photon.komoot.io/api/?limit=5&q="+encodeQuery(transfer.query.c_str());
    }else{
        url="https://api.met.no/weatherapi/locationforecast/2.0/compact?lat=";
        url+=String(transfer.place.lat/10000.,4)+"&lon="+String(transfer.place.lon/10000.,4);
    }
    WiFiClientSecure tls;
    tls.setCACert(location?geoRoots:roots);
    HTTPClient http;
    http.useHTTP10(true);
    http.setConnectTimeout(8000);
    http.setTimeout(12000);
    http.setUserAgent("epaper-weather-station/1.0 (+https://github.com/alexshemr/epaper-weather-station)");
    if(!http.begin(tls,url))return false;
    int status=http.GET();
    Serial.printf("%s HTTPS %d\n",location?"Photon":"MET",status);
    if(status!=200 && status!=203)return false;
    Reader input{http.getStream(),http.getSize()};
    if(location)return receivePlaces(input);
    Forecast& fresh=transfer.forecast;
    if(!readSeries(input,fresh)){
        truncated=input.truncated;
        Serial.printf("MET invalid series at byte %u (HTTP length %d)\n",unsigned(input.total),http.getSize());
        return false;
    }
    fresh.fetched=time(nullptr);
    if(!fresh.at(fresh.fetched/3600)){
        Serial.printf("MET no current data: first=%d last=%d now=%d\n",
            fresh.points[0].hour,fresh.points[fresh.count-1].hour,int(fresh.fetched/3600));
        return false;
    }
    return true;
}
void downloadTask(void*){
    for(;;){
        ulTaskNotifyTake(pdTRUE,portMAX_DELAY);
        bool truncated=false;
        transfer.ok=download(truncated);
        // Retry only incomplete transfers, never HTTP errors or invalid data.
        for(int i=0;truncated && i<2;++i){
            delay(2000u<<i);
            Serial.println("MET retry after incomplete response");
            transfer.ok=download(truncated);
        }
        xSemaphoreGive(complete);
    }
}
void finishDownload(){
    if(!busy || !xSemaphoreTake(complete,0))return;
    busy=false;
    const auto& p=transfer.place;
    if(transfer.kind==Request::Search){
        lastQuery=transfer.query;
        lastSearch=millis();
        lastResults=transfer.ok?transfer.results:String("");
    }else if(transfer.kind==Request::Resolve){
        if(!state.place.pending || transfer.query!=state.place.address)return;
        Location next=state.place;
        next.lat=p.lat;
        next.lon=p.lon;
        next.pending=false;
        state.locationError=!transfer.ok || !store(next);
        if(!state.locationError)state.place=next;
    }else if(sameForecastPoint(p,state.place)){
        retry=transfer.ok?3600000u:600000u;
        if(transfer.ok){
            publishedForecast=transfer.forecast;
            xQueueOverwrite(forecasts,&publishedForecast);
            Serial.printf("MET %d points\n",transfer.forecast.count);
        }
    }
}
void weather(){
    if(busy)return;
    if(state.place.pending){
        if(lookedUp)return;
        lookedUp=true;
        submit(Request::Resolve,state.place.address);
        return;
    }
    if(lastAttempt && millis()-lastAttempt<retry)return;
    lastAttempt=millis();
    submit(Request::Forecast);
}
} // namespace

void networkTask(void*){
    settings.begin("airdesk",false); // Keep the original NVS namespace for saved locations.
    auto loadPlace=[](Preferences& source){
        Location p;
        if(source.getBytesLength("place")!=sizeof(p) || source.getBytes("place",&p,sizeof(p))!=sizeof(p)
           || p.label[28] || p.address[160] || !validLabel(p.label) || p.offset < -12 || p.offset>14)return false;
        state.place=p;
        return true;
    };
    defaultPlace=!loadPlace(settings);
    if(defaultPlace){
        Preferences legacy;
        if(legacy.begin("sokol",true) && loadPlace(legacy)){
            defaultPlace=false;
            store(state.place);
        }
    }
    uint8_t lang=settings.getUChar("language",0);
    if(lang==uint8_t(Language::English) || lang==uint8_t(Language::Russian)){
        applyLanguage(Language(lang));
    }
    xQueueOverwrite(networkUpdates,&state);
    complete=xSemaphoreCreateBinary();
    if(!complete || xTaskCreate(downloadTask,"https",14336,nullptr,1,&worker)!=pdPASS){
        Serial.println("Cannot allocate HTTPS task");
        vTaskDelete(nullptr);
        return;
    }
    web.on("/",HTTP_GET,form);
    web.on("/language",HTTP_GET,language);
    web.on("/language",HTTP_POST,language);
    web.on("/auth",HTTP_POST,auth);
    web.on("/scan",HTTP_POST,scan);
    web.on("/status",HTTP_POST,status);
    web.on("/search",HTTP_POST,search);
    web.on("/save",HTTP_POST,saveForm);
    web.onNotFound([](){
        if(!viaAP())return reply(404,"Not found");
        web.sendHeader("Location","http://192.168.4.1/");
        web.send(302,"text/plain","");
    });
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    rotateAccess();
    web.begin();
    wifi_config_t config{};
    hasWifi=esp_wifi_get_config(WIFI_IF_STA,&config)==ESP_OK && config.sta.ssid[0];
    memset(&config,0,sizeof(config));
    if(hasWifi)WiFi.begin();
    unsigned connecting=millis();
    bool offered=false;
    for(;;){
        finishDownload();
        unsigned request=ulTaskNotifyTake(pdTRUE,0);
        Language choice=requestedLanguage(request);
        if(choice!=Language::Unset){
            if(state.language==Language::Unset && !setLanguage(choice))
                Serial.println("Language save failed");
            request=0;
        }
        if(request==2){
            closePortal();
            esp_wifi_set_storage(WIFI_STORAGE_FLASH);
            WiFi.disconnect(false,true);
            hasWifi=false;
            state.connected=false;
            rotateAccess();
        }
        bool needsSetup=!offered && WiFi.status()!=WL_CONNECTED && (!hasWifi || millis()-connecting>20000);
        if(state.language!=Language::Unset && (request || needsSetup)){
            openPortal();
            offered=true;
        }
        if(*state.key)dns.processNextRequest();
        web.handleClient();
        if(saved){
            delay(300);
            closePortal();
            if(submitted.ssid[0])xQueueOverwrite(credentials,&submitted);
            memset(&submitted,0,sizeof(submitted));
            saved=false;
        }else if(*state.key && millis()-opened>600000)closePortal();
        Credentials input;
        if(xQueueReceive(credentials,&input,0)){
            closePortal();
            connectWifi(input);
            memset(&input,0,sizeof(input));
            connecting=millis();
            offered=false;
            state.connected=false;
        }
        bool online=WiFi.status()==WL_CONNECTED;
        if(online && !state.connected){
            configTime(0,0,"pool.ntp.org","time.google.com","time.cloudflare.com");
            Serial.println("WiFi connected:");
        }
        if(!online && hasWifi && !*state.key && millis()-connecting>30000){
            WiFi.reconnect();
            connecting=millis();
        }
        bool changed=online!=state.connected || (online && WiFi.localIP().toString()!=state.access.ip);
        state.connected=online;
        if(changed)rotateAccess();
        static unsigned published=0;
        if(changed || millis()-published>150){
            xQueueOverwrite(networkUpdates,&state);
            published=millis();
        }
        if(online && !*state.key && time(nullptr)>1700000000)weather();
        delay(10);
    }
}
