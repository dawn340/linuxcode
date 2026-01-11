#include "ina219.h"
#include "esp_timer.h"
#include "esp_log.h"
#include <math.h>

#define SDA_GPIO    GPIO_NUM_4
#define SCL_GPIO    GPIO_NUM_5
#define SHUNT_RESISTOR_OHM 0.15f   // 实际分流电阻
#define BAT_FULL_mAh       700.0f // 电池容量
#define OCV_IDLE_CURRENT_A 0.02f  // 小于此电流认为静置
#define SOC_FUSION_ALPHA   0.1f   // 融合比例（OCV修正平滑度）

static const char *TAG = "BAT";

// OCV表 (示例：3.0V→0%，3.7V→100%)
static const float OCV_TABLE_V[]   = {3.00f, 3.20f, 3.30f, 3.40f, 3.50f, 3.60f, 3.70f};
static const float OCV_TABLE_SOC[] = {  0.0f, 10.0f, 25.0f, 45.0f, 70.0f, 90.0f,100.0f};
static const int OCV_TABLE_LEN = sizeof(OCV_TABLE_V) / sizeof(OCV_TABLE_V[0]);

// 电压→SOC线性插值
static float ocv_lookup_soc(float v)
{
    if (v <= OCV_TABLE_V[0]) return OCV_TABLE_SOC[0];
    if (v >= OCV_TABLE_V[OCV_TABLE_LEN-1]) return OCV_TABLE_SOC[OCV_TABLE_LEN-1];

    for (int i = 0; i < OCV_TABLE_LEN - 1; ++i) {
        float v0 = OCV_TABLE_V[i], v1 = OCV_TABLE_V[i+1];
        if (v >= v0 && v <= v1) {
            float soc0 = OCV_TABLE_SOC[i], soc1 = OCV_TABLE_SOC[i+1];
            float t = (v - v0) / (v1 - v0);
            return soc0 + t * (soc1 - soc0);
        }
    }
    return 0.0f;
}

void Voltage_acquisitiontask(void* pv)
{
    ina219_t dev;
    gpio_set_pull_mode(SDA_GPIO, GPIO_PULLUP_ONLY);
    gpio_set_pull_mode(SCL_GPIO, GPIO_PULLUP_ONLY);

    i2cdev_init();
    ESP_ERROR_CHECK(ina219_init_desc(&dev, 0x40, I2C_NUM_0, SDA_GPIO, SCL_GPIO));
    ESP_ERROR_CHECK(ina219_init(&dev));
    ESP_ERROR_CHECK(ina219_configure(&dev,
        INA219_BUS_RANGE_32V,
        INA219_GAIN_0_125,
        INA219_RES_12BIT_1S,
        INA219_RES_12BIT_1S,
        INA219_MODE_CONT_SHUNT_BUS));
    ESP_ERROR_CHECK(ina219_calibrate(&dev, SHUNT_RESISTOR_OHM));

    float remaining_mAh = BAT_FULL_mAh; // 初始满电
    int64_t last_us = esp_timer_get_time();

    while (1)
    {
        float bus_v=0, shunt_v=0, current_A=0, power_W=0;
        if (ina219_get_bus_voltage(&dev, &bus_v) != ESP_OK ||
            ina219_get_shunt_voltage(&dev, &shunt_v) != ESP_OK ||
            ina219_get_current(&dev, &current_A) != ESP_OK ||
            ina219_get_power(&dev, &power_W) != ESP_OK) {
            ESP_LOGW(TAG, "INA219 read failed");
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }

        // 时间差
        int64_t now_us = esp_timer_get_time();
        float dt_s = (now_us - last_us) / 1000000.0f;
        last_us = now_us;

        // 安时积分：ΔmAh = I(A)*Δt(s)/3600*1000
        float delta_mAh = current_A * dt_s / 3600.0f * 1000.0f;
        remaining_mAh -= delta_mAh; // 放电减少
        if (remaining_mAh < 0) remaining_mAh = 0;
        if (remaining_mAh > BAT_FULL_mAh) remaining_mAh = BAT_FULL_mAh;

        // 静置时使用 OCV 校正
        if (fabsf(current_A) < OCV_IDLE_CURRENT_A) {
            float ocv_soc = ocv_lookup_soc(bus_v + shunt_v);
            float ocv_mAh = BAT_FULL_mAh * ocv_soc / 100.0f;
            remaining_mAh = (1.0f - SOC_FUSION_ALPHA) * remaining_mAh + SOC_FUSION_ALPHA * ocv_mAh;
        }

        float soc = (remaining_mAh / BAT_FULL_mAh) * 100.0f;

         ESP_LOGI(TAG, "总线电压=%.3f V | 当前电流=%.6f A | 功率=%.3f W | 剩余容量=%.1f mAh (%.1f%%)",
                  bus_v + shunt_v, current_A, power_W, remaining_mAh, soc);

         ESP_LOGI(TAG, " 分流电压=%.6f V", shunt_v);
        vTaskDelay(pdMS_TO_TICKS(1000)); // 1秒采样
    }
}
