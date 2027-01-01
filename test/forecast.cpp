#include <assert.h>
#include <stdio.h>
#include "forecast_reader.h"
struct Source {
    FILE* file;
    int read(){return fgetc(file);}
    size_t readBytes(char *dst,size_t n){return fread(dst,1,n,file);}
};
int main(){
    Source s{fopen(".pio/met.json","rb")};
    assert(s.file);
    Forecast f;
    assert(readSeries(s,f));
    assert(f.count>50 && f.points[f.count-1].hour-f.points[0].hour>=168);
    assert(parseHour("1970-01-02T00:00:00Z")==24);
    assert(parseHour("2024-03-01T00:00:00Z")-parseHour("2024-02-28T00:00:00Z")==48);
    assert(parseHour("bad")==-1);
    assert(!readSeries(s,f));
    fclose(s.file);
    printf("MET: %d points, %d hours\n",f.count,f.points[f.count-1].hour-f.points[0].hour);
}
