#ifndef _TIME_API_H
#define _TIME_API_H

#include <Arduino.h>

typedef struct {
    String year;
    String month;
    String day;
    String hour;
    String minute;
} TimeInfo;

String time_info();
TimeInfo time_Info_Parse(String json);

#endif