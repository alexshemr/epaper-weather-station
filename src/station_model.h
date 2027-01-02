#pragma once
#include <stdint.h>

constexpr char stationName[] = "ePaper Weather Station";
static_assert(sizeof(stationName) <= 33, "Wi-Fi SSID exceeds 32 bytes");

enum Page { Home, Graphs, Weather };
struct Navigation {
    Page page=Home;
    int index=0;
    void home() { page=Home; index=0; }
    void tap(int key) {
        Page target=key==1 ? Graphs : Weather;
        index=page==target ? (index+1)%(key==1 ? 3 : 7) : 0;
        page=target;
    }
};

constexpr int missing=-32768;
struct Sample {
    int ppm=0;
    int16_t temp=missing, rh=missing; // tenths
};
struct History {
    static constexpr int capacity=1440;
    Sample data[capacity];
    int count=0, next=0;
    void push(Sample v) {
        data[next]=v;
        next=(next+1)%capacity;
        if(count<capacity) ++count;
    }
    Sample ago(int offset) const {
        return offset>=0 && offset<count ? data[(next+capacity-1-offset)%capacity] : Sample{};
    }
};
enum Co2State { NoReading, NormalAir, Ventilate, Urgent };
inline Co2State co2State(int ppm) {
    if(ppm<=0)return NoReading;
    if(ppm<1000)return NormalAir;
    return ppm<=2000?Ventilate:Urgent;
}
enum Sky : uint8_t { Unknown, Clear, Partly, Cloud, Rain, Snow, Storm, Fog };
struct Point {
    int hour=0; // UTC hours since Unix epoch
    int16_t temp=missing;
    uint16_t wind=0, rain=0; // tenths of m/s and mm per interval
    Sky sky=Unknown;
    int span=1;
};
struct Forecast {
    Point points[128];
    int count=0;
    int64_t fetched=0;
    const Point* at(int hour) const {
        for(int i=count-1;i>=0;--i) {
            const Point& p=points[i];
            if(p.hour<=hour) return hour-p.hour<6 ? &p : nullptr;
        }
        return nullptr;
    }
};
