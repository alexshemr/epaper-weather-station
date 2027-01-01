#pragma once
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

struct Location {
    int32_t lat=514779,lon=0; // ten-thousandths of a degree
    int offset=0;
    char label[29]="Гринвич";
    char address[161]={};
    bool pending=false;
};
inline bool sameForecastPoint(const Location& a,const Location& b){
    return !a.pending && !b.pending && a.lat==b.lat && a.lon==b.lon;
}
inline int localDay(int utcHour,int offset){return (utcHour+offset)/24;}
inline int localHour(int utcHour,int offset){return (utcHour+offset+24)%24;}
inline bool setCoordinates(double lat,double lon,Location& loc){
    if(!(fabs(lat)<=90 && fabs(lon)<=180))return false;
    loc.lat=lround(lat*10000);
    loc.lon=lround(lon*10000);
    loc.pending=false;
    return true;
}
inline bool coordinates(const char* pair,Location& loc){
    char *end;
    double lat=strtod(pair,&end);
    if(pair==end)return false;
    while(*end==' ') ++end;
    if(*end!=',')return false;
    auto second=end+1;
    double lon=strtod(second,&end);
    if(second==end)return false;
    while(*end==' ')++end;
    return !*end && setCoordinates(lat,lon,loc);
}
inline bool validLabel(const char* s){
    int n=0;
    while(*s){
        unsigned char c=*s++;
        if(c==208 || c==209){
            unsigned char b=*s++;
            if(!(c==208 ? (b==129 || b>=144 && b<=191) : (b>=128 && b<=143 || b==145)))return false;
        }else if(!((c>='a'&&c<='z') || (c>='A'&&c<='Z') || (c>='0'&&c<='9') || c=='-' || c==' ' || c=='.')) return false;
        if(++n>12)return false;
    }
    return n>0;
}
