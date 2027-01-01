#pragma once
#include <Arduino.h>
#ifdef EPAPER_WEATHER_STATION
#include "station_model.h"
#include "location.h"
#include "language.h"
#include "access.h"
extern QueueHandle_t forecasts;
extern QueueHandle_t roomUpdates;
#endif

struct Network {
#ifdef EPAPER_WEATHER_STATION
    bool connected=false,locationError=false;
    Language language=Language::Unset;
    Location place;
    Access access;
#endif
    char wifi[32] = "WiFi starting";
    char met[32] = "MET: waiting";
    char key[12] = "";
};

extern QueueHandle_t networkUpdates;
struct Credentials {
    char ssid[33];
    char password[64];
};
extern QueueHandle_t credentials;
extern TaskHandle_t networkHandle;
void networkTask(void*);
