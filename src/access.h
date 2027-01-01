#pragma once
#include <stdint.h>
#include <stdio.h>
constexpr int stationPort=80;
struct Access {
    char ip[16]={},pin[9]={};
    static constexpr int maxSide=33; // QR through version 4
    int size=0;
    uint8_t rows[maxSide][5]={};
    void link(char* dst,size_t length) const {
        snprintf(dst,length,"http://%s:%d/#%s",ip,stationPort,pin);
    }
    void set(int x,int y,bool black){
        if(black) rows[y][x/8]|=1<<(x%8);
    }
    bool dark(int x,int y) const {return rows[y][x/8]&(1<<(x%8));}
};
