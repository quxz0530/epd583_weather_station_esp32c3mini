#ifndef _WEATHER_DATA_H
#define _WEATHER_DATA_H

typedef struct
{
    String city;
    String weatherText;
    String weatherText1;
    String weatherTempNow;
    String weatherCodeNow;
    String weatherIconNow;
    String update_date;
    String update_time;
    String weatherCodeDay1;
    String weatherTempLow_Day0;
    String weatherTempHigh_Day0;
    int weatherTempLow_Day1;
    int weatherTempHigh_Day1;
    int AQI;
} WeatherInfo;

String baiduWeather(String id);
WeatherInfo baiduWeather_Parse(String json);
String seniverseWeather_Now(const char *city);
WeatherInfo seniverseWeather_Now_Parse(String json);
String seniverseWeather_3day(const char *city);
WeatherInfo seniverseWeather_3day_Parse(String json);

#endif