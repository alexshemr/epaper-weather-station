#include "station_model.h"
#include <assert.h>
#include <stdio.h>
int main() {
    Navigation n;
    n.tap(1); assert(n.page==Graphs && n.index==0);
    n.tap(1); assert(n.index==1);
    n.tap(2); assert(n.page==Weather && n.index==0);
    for(int i=0;i<7;i++) n.tap(2);
    assert(n.index==0);
    n.home(); assert(n.page==Home);
    History h;
    for(int i=0;i<1500;i++) h.push({i,223,430});
    assert(h.count==1440 && h.ago(0).ppm==1499 && h.ago(1439).ppm==60);
    assert(h.ago(1440).ppm==0);
    Forecast f;
    assert(!f.at(100));
    f.points[0]={100,20}; f.points[1]={101,-10}; f.points[2]={107,5}; f.count=3;
    assert(f.at(104)->temp==-10 && !f.at(113) && !f.at(99));
    assert(co2State(0)==NoReading && co2State(999)==NormalAir);
    assert(co2State(1000)==Ventilate && co2State(2000)==Ventilate);
    assert(co2State(2001)==Urgent);
    puts("station model OK");
}
