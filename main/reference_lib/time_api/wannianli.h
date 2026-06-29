#ifndef _WANNIANLI_H
#define _WANNIANLI_H

#include <Arduino.h>

typedef struct
{
    String year;
    String month;
    String day;
    String week;
    String ganzhi_year;
    String yi;
    String ji;
    String lunar_month;
    String lunar_day;
    String jieqi;
    String jieqi_msg;
} WannianliInfo;

String wannianli_Info();
WannianliInfo wannianli_Info_Parse(String json);

#endif