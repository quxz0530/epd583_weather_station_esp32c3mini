#include <time_api.h>
#include <ArduinoJson.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <project_secrets.h>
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

String time_info(){
    String url = String("https://cn.apihz.cn/api/time/getapi.php?id=") + APPHZ_APP_ID + "&key=" + APPHZ_APP_KEY + "&type=20";
    return httpGetWithTimeout(url.c_str());
}

TimeInfo time_Info_Parse(String json){

    JsonDocument doc;
    TimeInfo timeInfo= {};
    DeserializationError error = deserializeJson(doc, json);

    if (error) {
    Serial.print("deserializeJson() failed: ");
    Serial.println(error.c_str());
    return timeInfo;
    }

    int code = doc["code"]; // 200
    const char* y = doc["y"]; // "2025"
    const char* m = doc["m"]; // "07"
    const char* d = doc["d"]; // "13"
    const char* h = doc["h"]; // "05"
    const char* i = doc["i"]; // "32"
    const char* s = doc["s"]; // "11"
    long sjc = doc["sjc"]; // 1752399131

    timeInfo.year = y;
    timeInfo.month = m;
    timeInfo.day = d;
    timeInfo.hour = h;
    timeInfo.minute = i;

    return timeInfo;
}
