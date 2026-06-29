#ifndef _IP_LOCATION_H
#define _IP_LOCATION_H

#include <Arduino.h>

// IP 地理位置查询结果
typedef struct {
    bool success;           // 查询是否成功
    String ip;              // 查询的 IP 地址
    String country;         // 国家
    String province;        // 省份/直辖市
    String city;            // 城市名（中文）
    String cityPinyin;      // 城市拼音（用于匹配 city_code_map）
    String district;        // 区/县
    String isp;             // 运营商
    String message;         // 失败时的错误信息
} IpLocationResult;

// 函数声明
IpLocationResult getLocationByIP();
String getPublicIP();
String matchCityToCode(const String& cityPinyin);
bool fuzzyMatchCity(const String& input, String& matchedCity);
String chineseToPinyin(const String& chinese);
String getAutoCityIfNeeded();

#endif
