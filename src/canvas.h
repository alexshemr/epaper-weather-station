#pragma once
#include "glyphs.h"
#include <string.h>
#include <stdlib.h>
#include <stdarg.h>
#include <stdio.h>
#include <math.h>

struct Canvas {
    unsigned char bits[300][50]={};
    bool clipped=false;
    void pixel(int x,int y,bool black=true){
        if(x<0 || x>=400 || y<0 || y>=300){clipped=true;return;}
        auto mask=128>>(x%8);
        if(black) bits[y][x/8]|=mask;
        else bits[y][x/8]&=~mask;
    }
    void rect(int x,int y,int w,int h,bool black=true){
        for(int i=y;i<y+h;i++) for(int j=x;j<x+w;j++) pixel(j,i,black);
    }
    void line(int x,int y,int X,int Y){
        int dx=abs(X-x),dy=-abs(Y-y),err=dx+dy;
        while(true){
            pixel(x,y);
            if(x==X && y==Y) break;
            int e=2*err;
            if(e>=dy){err+=dy;x+=x<X?1:-1;}
            if(e<=dx){err+=dx;y+=y<Y?1:-1;}
        }
    }
    void disk(int x,int y,int r,bool black=true){
        for(int i=-r;i<=r;i++) for(int j=-r;j<=r;j++)
            if(i*i+j*j<=r*r) pixel(x+j,y+i,black);
    }
    static const Glyph* glyph(const Font& f,const char*& s){
        unsigned c=(unsigned char)*s++;
        if(c>=192){
            int n=c>=224?2:1;
            c&=n==2?15:31;
            while(n-- && *s) c=c*64+(*s++&63);
        }
        for(int i=0;i<f.count;i++) if(f.glyphs[i].code==c) return f.glyphs+i;
        return nullptr;
    }
    enum Align {Left,Center,Right};
    void text(int x,int y,const Font& f,Align a,bool black,const char* fmt,...){
        char buf[128];
        va_list args;
        va_start(args,fmt);
        vsnprintf(buf,sizeof(buf),fmt,args);
        va_end(args);
        int width=0;
        for(const char* p=buf; *p;){
            auto g=glyph(f,p);
            if(g) width+=g->width;
            else clipped=true;
        }
        x-=a==Right ? width : a==Center ? width/2 : 0;
        for(const char* p=buf; *p;){
            auto g=glyph(f,p);
            if(!g) continue;
            for(int i=0;i<f.height;i++){
                auto row=f.bits+g->offset+i*((g->width+7)/8);
                for(int j=0;j<g->width;j++) if(row[j/8]&(128>>(j%8))) pixel(x+j,y+i,black);
            }
            x+=g->width;
        }
    }
};
struct Rows {int y,height;};
inline Rows changedRows(const Canvas& a,const Canvas& b){
    int lo=300,hi=-1;
    for(int y=0;y<300;y++) if(memcmp(a.bits[y],b.bits[y],50)){
        if(lo>y)lo=y;
        hi=y;
    }
    return hi<0 ? Rows{0,0} : Rows{lo,hi-lo+1};
}
