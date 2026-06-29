#include <ArduinoJson.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <project_secrets.h>
#include <weather_data.h>
#include <string>

// HTTP 请求超时时间 (毫秒)
#define HTTP_TIMEOUT_MS 4000
// 最大重试次数
#define MAX_RETRY_COUNT 2
// 重试间隔 (毫秒)
#define RETRY_DELAY_MS 500

// 带超时和重试的 HTTP GET 请求
static String httpGetWithTimeout(const char* url)
{
    String payload = "";

    esp_http_client_config_t config = {};
    config.url = url;
    config.timeout_ms = HTTP_TIMEOUT_MS;
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.keep_alive_enable = false;

    for (int retry = 0; retry < MAX_RETRY_COUNT; retry++)
    {
        esp_http_client_handle_t client = esp_http_client_init(&config);
        if (client == nullptr)
        {
            Serial.println("HTTP客户端初始化失败");
            break;
        }

        esp_err_t err = esp_http_client_open(client, 0);
        int httpCode = err == ESP_OK ? esp_http_client_fetch_headers(client) : -1;

        if (err == ESP_OK)
        {
            httpCode = esp_http_client_get_status_code(client);
            if (httpCode == 200)
            {
                std::string response;
                char buffer[256];
                int read_len = 0;
                while ((read_len = esp_http_client_read(client, buffer, sizeof(buffer))) > 0)
                {
                    response.append(buffer, read_len);
                }
                payload = String(response.c_str());
            }
        }

        esp_http_client_close(client);
        esp_http_client_cleanup(client);

        if (httpCode == 200 && payload.length() > 0)
        {
            break;
        }
        else
        {
            Serial.printf("HTTP请求失败，错误码: %d，重试次数: %d/%d\n", httpCode, retry + 1, MAX_RETRY_COUNT);
            if (retry < MAX_RETRY_COUNT - 1)
            {
                delay(RETRY_DELAY_MS);
            }
        }
    }

    return payload;
}

// 百度地图API
String baiduWeather(String id)
{
    String url = String("https://api.map.baidu.com/weather/v1/?district_id=") + id + "&data_type=now&ak=" + BAIDU_WEATHER_AK;
    return httpGetWithTimeout(url.c_str());
}

WeatherInfo baiduWeather_Parse(String json)
{
    JsonDocument doc;
    WeatherInfo weatherInfo = {};
    DeserializationError error = deserializeJson(doc, json);

    if (error)
    {
        Serial.print("deserializeJson() failed: ");
        Serial.println(error.c_str());
        return weatherInfo;
    }

    int status = doc["status"]; // 0

    JsonObject result_location = doc["result"]["location"];
    const char *result_location_country = result_location["country"]; // "中国"
    const char *result_location_province =
        result_location["province"];                            // "北京市"
    const char *result_location_city = result_location["city"]; // "北京市"
    const char *result_location_name = result_location["name"]; // "朝阳"
    const char *result_location_id = result_location["id"];     // "110105"

    JsonObject result_now = doc["result"]["now"];
    const char *result_now_text = result_now["text"];             // "晴"
    int result_now_temp = result_now["temp"];                     // 34
    int result_now_feels_like = result_now["feels_like"];         // 36
    int result_now_rh = result_now["rh"];                         // 37
    const char *result_now_wind_class = result_now["wind_class"]; // "2级"
    const char *result_now_wind_dir = result_now["wind_dir"];     // "南风"
    int result_now_prec_1h = result_now["prec_1h"];               // 0
    int result_now_clouds = result_now["clouds"];                 // 2
    int result_now_vis = result_now["vis"];                       // 30000
    int result_now_aqi = result_now["aqi"];                       // 44
    int result_now_pm25 = result_now["pm25"];                     // 3
    int result_now_pm10 = result_now["pm10"];                     // 9
    int result_now_no2 = result_now["no2"];                       // 7
    int result_now_so2 = result_now["so2"];                       // 3
    int result_now_o3 = result_now["o3"];                         // 140
    float result_now_co = result_now["co"];                       // 0.3
    const char *result_now_uptime = result_now["uptime"];         // "20250706142500"

    const char *message = doc["message"]; // "success"

    // Serial.printf("天气图标：%s\n", result_now_text);
    // Serial.printf("当前温度：%d\n", result_now_temp);

    // weatherInfo.weatherText = result_now_text;
    // weatherInfo.weatherTempNow = result_now_temp;
    weatherInfo.AQI = result_now_aqi;
    return weatherInfo;
}

// 心知天气API，实况天气
String seniverseWeather_Now(const char *city)
{
    String url = String("https://api.seniverse.com/v3/weather/now.json?key=") + SENIVERSE_API_KEY + "&location=" + city + "&language=zh-Hans&unit=c";
    return httpGetWithTimeout(url.c_str());
}

WeatherInfo seniverseWeather_Now_Parse(String json)
{
    JsonDocument doc;
    WeatherInfo weatherInfo = {};
    DeserializationError error = deserializeJson(doc, json);

    if (error)
    {
        Serial.print("deserializeJson() failed: ");
        Serial.println(error.c_str());
        return weatherInfo;
    }

    JsonObject results_0 = doc["results"][0];

    JsonObject results_0_location = results_0["location"];
    const char *results_0_location_id =
        results_0_location["id"]; // "WX4FBXXFKE4F"
    const char *results_0_location_name =
        results_0_location["name"]; // "Beijing"
    const char *results_0_location_country =
        results_0_location["country"]; // "CN"
    const char *results_0_location_path =
        results_0_location["path"]; // "Beijing,Beijing,China"
    const char *results_0_location_timezone =
        results_0_location["timezone"]; // "Asia/Shanghai"
    const char *results_0_location_timezone_offset =
        results_0_location["timezone_offset"]; // "+08:00"

    JsonObject results_0_now = results_0["now"];
    const char *results_0_now_text = results_0_now["text"]; // "Cloudy"
    const char *results_0_now_code = results_0_now["code"]; // "4"
    const char *results_0_now_temperature =
        results_0_now["temperature"]; // "31"

    const char *results_0_last_update =
        results_0["last_update"]; // "2025-07-07T20:04:13+08:00"

    char date_part[6] = {0}; // 存储 "07-07" + 结束符
    char time_part[6] = {0}; // 存储 "20:04" + 结束符

    strncpy(date_part, results_0_last_update + 5, 5);
    strncpy(time_part, results_0_last_update + 11, 5);

    weatherInfo.city = results_0_location_name;
    weatherInfo.weatherText = results_0_now_text;
    weatherInfo.weatherTempNow = results_0_now_temperature;
    weatherInfo.weatherCodeNow = results_0_now_code;
    weatherInfo.update_date = date_part;
    weatherInfo.update_time = time_part;

    return weatherInfo;
}

String seniverseWeather_3day(const char *city)
{
    String url = String("https://api.seniverse.com/v3/weather/daily.json?key=") + SENIVERSE_API_KEY + "&location=" + city + "&language=zh-Hans&unit=c&start=0&days=5";
    return httpGetWithTimeout(url.c_str());
}

WeatherInfo seniverseWeather_3day_Parse(String json)
{

    JsonDocument doc;
    WeatherInfo weatherInfo = {};

    DeserializationError error = deserializeJson(doc, json);

    if (error)
    {
        Serial.print("deserializeJson() failed: ");
        Serial.println(error.c_str());
        return weatherInfo;
    }

    JsonObject results_0 = doc["results"][0];

    JsonObject results_0_location = results_0["location"];
    const char *results_0_location_id = results_0_location["id"];                           // "WX4FBXXFKE4F"
    const char *results_0_location_name = results_0_location["name"];                       // "北京"
    const char *results_0_location_country = results_0_location["country"];                 // "CN"
    const char *results_0_location_path = results_0_location["path"];                       // "北京,北京,中国"
    const char *results_0_location_timezone = results_0_location["timezone"];               // "Asia/Shanghai"
    const char *results_0_location_timezone_offset = results_0_location["timezone_offset"]; // "+08:00"

    for (JsonObject results_0_daily_item : results_0["daily"].as<JsonArray>())
    {

        const char *results_0_daily_item_date = results_0_daily_item["date"];                     // "2025-07-13", "2025-07-14", ...
        const char *results_0_daily_item_text_day = results_0_daily_item["text_day"];             // "晴", "阴", "小雨"
        const char *results_0_daily_item_code_day = results_0_daily_item["code_day"];             // "0", "9", "13"
        const char *results_0_daily_item_text_night = results_0_daily_item["text_night"];         // "多云", "雷阵雨", "多云"
        const char *results_0_daily_item_code_night = results_0_daily_item["code_night"];         // "4", "11", "4"
        const char *results_0_daily_item_high = results_0_daily_item["high"];                     // "36", "35", "31"
        const char *results_0_daily_item_low = results_0_daily_item["low"];                       // "25", "25", "24"
        const char *results_0_daily_item_rainfall = results_0_daily_item["rainfall"];             // "0.00", "29.50", "0.83"
        const char *results_0_daily_item_precip = results_0_daily_item["precip"];                 // "0.00", "0.96", "0.42"
        const char *results_0_daily_item_wind_direction = results_0_daily_item["wind_direction"]; // "东北", "南", ...
        const char *results_0_daily_item_wind_direction_degree = results_0_daily_item["wind_direction_degree"];
        const char *results_0_daily_item_wind_speed = results_0_daily_item["wind_speed"]; // "8.4", "8.4", "3.0"
        const char *results_0_daily_item_wind_scale = results_0_daily_item["wind_scale"]; // "2", "2", "1"
        const char *results_0_daily_item_humidity = results_0_daily_item["humidity"];     // "68", "51", "65"
    }

    const char *results_0_last_update = results_0["last_update"]; // "2025-07-13T08:00:00+08:00"

    JsonObject day0 = results_0["daily"][0];
    JsonObject day1 = results_0["daily"][1];

    weatherInfo.weatherTempHigh_Day0 = day0["high"].as<String>();
    weatherInfo.weatherTempLow_Day0 = day0["low"].as<String>();
    weatherInfo.weatherTempHigh_Day1 = day1["high"].as<int>();
    weatherInfo.weatherTempLow_Day1 = day1["low"].as<int>();
    weatherInfo.weatherCodeDay1 = day1["code_day"].as<String>();
    weatherInfo.weatherText1 = day1["text_day"].as<String>();

    return weatherInfo;
}
