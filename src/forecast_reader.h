#pragma once
#include "station_model.h"
#include <ArduinoJson.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

inline int parseHour(const char* iso) {
    int y,m,d,h;
    if(!iso || strlen(iso)!=20 || strcmp(iso+13,":00:00Z") ||
       sscanf(iso,"%4d-%2d-%2dT%2d",&y,&m,&d,&h)!=4 ||
       y<1970 || y>2099 || m<1 || m>12 || h<0 || h>23) return -1;
    const int days[]={31,28+(y%4==0),31,30,31,30,31,31,30,31,30,31};
    if(d<1 || d>days[m-1]) return -1;
    int total=365*(y-1970)+(y-1969)/4+d-1;
    for(int i=1;i<m;i++) total+=days[i-1];
    return 24*total+h;
}

inline Sky skyCode(const char* code) {
    if(strstr(code,"thunder")) return Storm;
    if(strstr(code,"snow") || strstr(code,"sleet")) return Snow;
    if(strstr(code,"rain")) return Rain;
    if(strstr(code,"fog")) return Fog;
    if(strstr(code,"partly") || strstr(code,"fair")) return Partly;
    if(strstr(code,"cloud")) return Cloud;
    return strstr(code,"clear") ? Clear : Unknown;
}

inline bool decodePoint(JsonDocument& doc,Point& p) {
    p.hour=parseHour(doc["time"] | "");
    JsonObjectConst data=doc["data"];
    auto details=data["instant"]["details"];
    if(p.hour<0 || !details["air_temperature"].is<float>()) return false;
    float t=details["air_temperature"];
    float wind=details["wind_speed"] | 0.f;
    p.span=data["next_1_hours"].is<JsonObjectConst>() ? 1 : 6;
    auto period=data[p.span==1 ? "next_1_hours" : "next_6_hours"];
    float mm=period["details"]["precipitation_amount"] | 0.f;
    if(!(t>=-100 && t<=80 && wind>=0 && wind<=200 && mm>=0 && mm<=2000)) return false;
    p.temp=lroundf(t*10);
    p.wind=lroundf(wind*10);
    p.rain=lroundf(mm*10);
    p.sky=skyCode(period["summary"]["symbol_code"] | "");
    return true;
}

// Keep one JSON object in RAM. ArduinoJson stops at its matching closing brace.
template<class Input> bool readSeries(Input& stream, Forecast& result) {
    const char* token="\"timeseries\"";
    int n=0;
    for(int i=0;token[n];i++){
        if(i>=4096) return false;
        int c=stream.read();
        if(c<0) return false;
        n=c==token[n] ? n+1 : (c=='"');
    }
    auto next=[&](){
        int c;
        do { c=stream.read(); } while(c>=0 && c<=32);
        return c;
    };
    if(next()!=':' || next()!='[') return false;
    JsonDocument doc;
    int count=0;
    while(count<128) {
        if(deserializeJson(doc,stream)) return false;
        Point& p=result.points[count];
        if(!decodePoint(doc,p) || (count && p.hour<=result.points[count-1].hour)) return false;
        ++count;
        int c=next();
        if(c==']'){
            if(result.points[count-1].hour-result.points[0].hour<168) return false;
            result.count=count;
            return true;
        }
        if(c!=',') return false;
    }
    return false;
}
