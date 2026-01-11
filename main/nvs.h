#ifndef __NVS_H__
#define __NVS_H__

#include "esp_err.h"

#define BLE_NAME_MAX_LEN        40      // 蓝牙名称最大长度（含'\0'）
#define BLE_NVS_NAME_KEY        "device_name"  // NVS中存储蓝牙名称的键名
#define NVS_TOTAL_BATTERY_CAPACITY_KEY           "total_battery"  //电池总容量
#define NVS_CHARGING_VOLTAGE_KEY           "charging_volt"  // 充电电压充满电压
#define NVS_REMAINING_CAPACITY_KEY           "remaining_cap"  // 剩余电池容量
#define NVS_DISCHARGING_VOLTAGE_KEY           "discharg_volt"  // 放空电压
#define NVS_LOW_CAP_ALERT_KEY           "low_cap_alert"  // 低容量报警


// NVS 命名空间（可自定义，用于区分不同类型的存储数据，如"device_config"、"user_data"）
// 初始化NVS
esp_err_t nvs_init(void);
// 读取蓝牙的名称
esp_err_t ble_nvs_name_read(char *out_name, const char *default_name) ;
// 写入蓝牙的名称
esp_err_t ble_nvs_name_write(const char *new_name, char *char_value_buf, size_t char_buf_len);
// 写入总电池容量
esp_err_t ble_nvs_total_batt_cap_write(uint32_t new_capacity, uint32_t *char_value) ;
// 读取总电池容量
esp_err_t ble_nvs_total_batt_cap_read(uint32_t *out_capacity, uint32_t default_cap);
// 写入充满电压
esp_err_t ble_nvs_charging_vol_write(uint32_t new_vol, uint32_t *char_value);
// 读取充满电压
esp_err_t ble_nvs_charging_vol_read(uint32_t *out_vol, uint32_t default_vol);



// 处理BLE特征读取事件
esp_err_t ble_nvs_handle_read(const char *char_value_buf, uint8_t *out_rsp_value, size_t *out_rsp_len) ;
// 处理BLE特征写入事件
esp_err_t ble_nvs_handle_write(const uint8_t *write_value, size_t write_len, 
                              char *char_value_buf, size_t char_buf_len) ;
// 写入剩余电池容量
esp_err_t ble_nvs_remaining_cap_write(uint32_t new_capacity, uint32_t *char_value);
// 读取剩余电池容量
esp_err_t ble_nvs_remaining_cap_read(uint32_t *out_capacity, uint32_t default_cap);
// 写入放空电压
esp_err_t ble_nvs_discharging_vol_write(uint32_t new_vol, uint32_t *char_value);
// 读取放空电压
esp_err_t ble_nvs_discharging_vol_read(uint32_t *out_vol, uint32_t default_vol);
// 写入低容量报警
esp_err_t ble_nvs_low_cap_alert_write(uint32_t new_alert, uint32_t *char_value);
// 读取低容量报警
esp_err_t ble_nvs_low_cap_alert_read(uint32_t *out_alert, uint32_t default_alert);
// 初始化NVS中的所有数据
void nvs_data_init(void);

#endif  