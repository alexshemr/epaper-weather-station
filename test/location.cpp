#include <assert.h>
#include "location.h"
#include <stdio.h>
int main(){
    Location p;
    Location original=p;
    assert(sameForecastPoint(p,original));
    p.offset=2;
    assert(sameForecastPoint(p,original));
    p.pending=true;
    assert(!sameForecastPoint(p,original));
    assert(coordinates("51.4779, 0.0000",p));
    assert(p.lat==514779 && p.lon==0);
    assert(coordinates("-33.91, -70.54",p));
    assert(!sameForecastPoint(p,original));
    assert(!coordinates("91, 23",p) && !coordinates("0,180.1",p));
    assert(!coordinates("NaN, 20",p) && !coordinates("55, 37test",p));
    assert(!coordinates("Лондон",p));
    assert(localDay(21,3)==1 && localDay(20,3)==0 && localDay(24,-4)==0);
    assert(localHour(24,-4)==20);
    assert(validLabel("Гринвич") && !validLabel("<script>") && !validLabel("Too long location name"));
    puts("location OK");
}
