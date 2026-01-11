// 1. 头文件引用（按“基础→BLE→FreeRTOS→NVS”顺序）
#include <stdio.h>
#include <string.h>
#include "esp_system.h"
#include "esp_err.h"
#include "esp_log.h"
// BLE 核心头文件（必须先引 esp_bt.h 和 esp_bt_defs.h，否则类型未定义）
#include "esp_bt.h"
#include "esp_bt_defs.h"
#include "esp_bt_main.h"
#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "esp_gatt_common_api.h"
// FreeRTOS 头文件（互斥锁依赖）
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
// NVS 头文件
#include "nvs.h"
#include "nvs_flash.h"
#include "ble_app.h"
#include "lvgl_demo/ui.h"
#include "lvgl.h"
#include "demo.h"

//这个是最后真实的值，包括小数这些
extern uint32_t battery_capvalue;
extern float charge_volvalue;
extern float discharge_volvalue;
extern uint32_t least_capvalue;
extern uint32_t low_alertvalue;


static const char *TAG = "BLE_NVS_NAME";
extern SemaphoreHandle_t data_mutex;
//初始读取一下nvs里面所有的值、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、
// 特征1：电池总容量（整数）
extern uint32_t sv1_char1_total_batt_cap;  // 初始化为0，后续从NVS读取
// 特征2：充电电压（充满电压）（浮点数）
extern uint32_t  sv1_char2_charging_vol;   // 初始化为0，后续从NVS读取
// 特征3：放空电压（浮点数）
extern uint32_t sv1_char3_discharging_vol; // 初始化为0，后续从NVS读取  
// 特征4：剩余电池容量（整数）
extern uint32_t sv1_char4_remaining_cap;   // 初始化为0，后续从NVS读取
// 特征5：蓝牙名称（字符串）
extern char ble_name[40];
// 特征6：设置低容量报警（整数）
extern uint32_t sv1_char6_low_cap_alert;   // 初始化为0，后续从NVS读取

// NVS 命名空间（可自定义，用于区分不同类型的存储数据，如"device_config"、"user_data"）
#define NVS_NAMESPACE "ble_cfg" // NVS命名空间（用于存储蓝牙配置）

///////读取蓝牙名字并且修改、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、、
esp_err_t nvs_init(void)
{
    esp_err_t err = nvs_flash_init();  // 初始化 NVS Flash

    // 处理初始化失败场景（常见于 NVS 分区损坏或版本不兼容）
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGI(TAG, "NVS init failed, try to erase NVS flash");
        // 擦除 NVS 分区（会清除所有 NVS 数据，谨慎使用）
        err = nvs_flash_erase();
        // 擦除后重新初始化
        err = nvs_flash_init();
        if (err != ESP_OK) {
            ESP_LOGI(TAG, "NVS init failed after erase: 0x%x", err);
            return err;
        }
    }
    return err;
}
// 读取NVS中的蓝牙名称//////////////////////////////////////////////////////////////////////////////////////////
esp_err_t ble_nvs_name_read(char *out_name, const char *default_name) {
    if (out_name == NULL || default_name == NULL) {
        ESP_LOGI(TAG, "Invalid input: out_name or default_name is NULL");
        return ESP_ERR_INVALID_ARG;
    }

    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGI(TAG, "Open NVS namespace failed: 0x%x", err);
        // 打开失败时使用默认名称
        strncpy(out_name, default_name, BLE_NAME_MAX_LEN - 1);
        out_name[BLE_NAME_MAX_LEN - 1] = '\0';
        return err;
    }

    // 读取NVS中的名称（先获取长度，再读取内容）
    size_t name_len = BLE_NAME_MAX_LEN;
    err = nvs_get_str(nvs_handle, BLE_NVS_NAME_KEY, out_name, &name_len);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        // NVS中无数据，使用默认名称
        strncpy(out_name, default_name, BLE_NAME_MAX_LEN - 1);
        out_name[BLE_NAME_MAX_LEN - 1] = '\0';
        ESP_LOGI(TAG, "No name in NVS, use default: %s", out_name);
        err = ESP_OK;  // 视为“成功使用默认值”
    } else if (err != ESP_OK) {
        ESP_LOGI(TAG, "Read name from NVS failed: 0x%x", err);
        // 读取失败时使用默认名称
        strncpy(out_name, default_name, BLE_NAME_MAX_LEN - 1);
        out_name[BLE_NAME_MAX_LEN - 1] = '\0';
    } else {
        ESP_LOGI(TAG, "Read name from NVS: %s", out_name);
    }

    nvs_close(nvs_handle);
    return err;
}
// 写入NVS中的蓝牙名称//////////////////////////////////////////////////////////////////////////////////////////
esp_err_t ble_nvs_name_write(const char *new_name, char *char_value_buf, size_t char_buf_len)
{
    if (new_name == NULL || char_value_buf == NULL) {
        ESP_LOGI(TAG, "Invalid input: new_name or char_value_buf is NULL");
        return ESP_ERR_INVALID_ARG;
    }

 // 检查名称长度（不含'\0'的长度需≤BLE_NAME_MAX_LEN-1）
    size_t new_name_len = strlen(new_name);
    if (new_name_len >= BLE_NAME_MAX_LEN) {
        ESP_LOGE(TAG, "Name too long (max %d chars)", BLE_NAME_MAX_LEN - 1);
        return ESP_ERR_INVALID_SIZE;
    }
// 1. 写入NVS中的名称
    nvs_handle_t nvs_handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Open NVS namespace failed: 0x%x", err);
        return err;
    }
    err = nvs_set_str(nvs_handle, BLE_NVS_NAME_KEY, new_name);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Write name to NVS failed: 0x%x", err);
        nvs_close(nvs_handle);
        return err;
    }
    nvs_commit(nvs_handle);
    nvs_close(nvs_handle);

    // 2. 更新蓝牙名称
    esp_ble_gap_set_device_name(new_name);

     // 3. 同步到BLE特征值缓存
    strncpy(char_value_buf, new_name, char_buf_len - 1);
    char_value_buf[char_buf_len - 1] = '\0';  // 强制补结束符
    return ESP_OK;
}
/**
 * @brief  处理BLE特征读取事件
 */
//
esp_err_t ble_nvs_handle_read(const char *char_value_buf, uint8_t *out_rsp_value, size_t *out_rsp_len) {
    if (char_value_buf == NULL || out_rsp_value == NULL || out_rsp_len == NULL) {
        ESP_LOGE(TAG, "Invalid input for read handle");
        return ESP_ERR_INVALID_ARG;
    }

    // 响应长度 = 字符串长度 + 1（含'\0'，避免APP读取乱码）
    *out_rsp_len = strlen(char_value_buf) + 1;
    memcpy(out_rsp_value, char_value_buf, *out_rsp_len);
    ESP_LOGI(TAG, "Handle read: name=%s, len=%d", char_value_buf, *out_rsp_len);

    return ESP_OK;
}

/**
 * @brief  处理BLE特征写入事件
 */
esp_err_t ble_nvs_handle_write(const uint8_t *write_value,size_t write_len,char *char_value_buf,size_t char_buf_len) {
    if (write_value == NULL || char_value_buf == NULL || char_buf_len < BLE_NAME_MAX_LEN) {
        ESP_LOGE(TAG, "Invalid input for write handle");
        return ESP_ERR_INVALID_ARG;
    }

    // 1. 解析写入的名称（截断过长数据，补'\0'）
    char new_name[BLE_NAME_MAX_LEN] = {0};
    size_t copy_len = (write_len > BLE_NAME_MAX_LEN - 1) ? (BLE_NAME_MAX_LEN - 1) : write_len;
    memcpy(new_name, write_value, copy_len);
    new_name[copy_len] = '\0';  // 强制补结束符（即使APP未发送）
    ESP_LOGI(TAG, "Received new name: %s (raw len: %d)", new_name, write_len);
    esp_err_t err = ble_nvs_name_write(new_name, char_value_buf, char_buf_len);
    esp_ble_gap_set_device_name(new_name);
    // 2. 写入NVS并更新BLE
    return err;
}
///////////////////////电池总容量/////////////////////////////////////////////////////////////////////////////////////
esp_err_t ble_nvs_total_batt_cap_read(uint32_t *out_capacity, uint32_t default_cap) {
    // 参数校验
    if (out_capacity == NULL) {
        ESP_LOGE(TAG, "Invalid input: out_capacity is NULL");
        return ESP_ERR_INVALID_ARG;
    }

    nvs_handle_t nvs_handle;
    // 打开NVS命名空间（与蓝牙名称共用"ble_cfg"）
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Open NVS namespace failed: 0x%x", err);
        *out_capacity = default_cap;  // 打开失败用默认值
        return err;
    }

    // 读取NVS中的电池总容量（uint32_t类型）
    err = nvs_get_u32(nvs_handle, NVS_TOTAL_BATTERY_CAPACITY_KEY, out_capacity);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        // 键不存在，使用默认值
        *out_capacity = default_cap;
        ESP_LOGW(TAG, "Total battery capacity not found in NVS, use default: %lu mAh", default_cap);
        err = ESP_OK;
    } else if (err != ESP_OK) {
        ESP_LOGE(TAG, "Read total battery capacity failed: 0x%x", err);
        *out_capacity = default_cap;  // 读取失败用默认值
    } else {
        ESP_LOGI(TAG, "Read total battery capacity from NVS: %lu mAh", *out_capacity);
    }

    nvs_close(nvs_handle);
    return err;
}
// 写入NVS中的电池总容量//////////////////////////////////////////////////////////////////////////////////////////
esp_err_t ble_nvs_total_batt_cap_write(uint32_t new_capacity, uint32_t *char_value) {
    // 参数校验
    if (char_value == NULL) {
        ESP_LOGE(TAG, "Invalid input: char_value is NULL");
        return ESP_ERR_INVALID_ARG;
    }
    nvs_handle_t nvs_handle;
    // 打开NVS命名空间（可写模式）
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Open NVS namespace failed: 0x%x", err);
        return err;
    }

    // 写入新的电池总容量到NVS
    err = nvs_set_u32(nvs_handle, NVS_TOTAL_BATTERY_CAPACITY_KEY, new_capacity);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Write total battery capacity to NVS failed: 0x%x", err);
        nvs_close(nvs_handle);
        return err;
    }

    // 提交写入（必须调用，否则不生效）
    err = nvs_commit(nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Commit total battery capacity failed: 0x%x", err);
        nvs_close(nvs_handle);
        return err;
    }

    // 同步到特征缓存（确保BLE特征值与NVS一致）
    *char_value = new_capacity;
    ESP_LOGI(TAG, "Write total battery capacity success: %lu mAh (synced to char)", new_capacity);

    nvs_close(nvs_handle);
    return ESP_OK;
}
// 写入NVS中的充满电压//////////////////////////////////////////////////////////////////////////////////////////
//设置充满电压
esp_err_t ble_nvs_charging_vol_write(uint32_t new_vol, uint32_t *char_value) {
    // 参数校验
    if (char_value == NULL) {
        ESP_LOGE(TAG, "Invalid input: char_value is NULL");
        return ESP_ERR_INVALID_ARG;
    }
    nvs_handle_t nvs_handle;
    // 打开NVS命名空间（可写模式）
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Open NVS namespace failed: 0x%x", err);
        return err;
    }

    // 写入新的充满电压到NVS
    err = nvs_set_u32(nvs_handle, NVS_CHARGING_VOLTAGE_KEY, new_vol);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Write charging voltage to NVS failed: 0x%x", err);
        nvs_close(nvs_handle);  
        return err;
    }

    // 提交写入（必须调用，否则不生效）
    err = nvs_commit(nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Commit charging voltage failed: 0x%x", err);
        nvs_close(nvs_handle);  
        return err;
    }

    // 同步到特征缓存（确保BLE特征值与NVS一致）
    *char_value = new_vol;
    ESP_LOGI(TAG, "Write charging voltage success: %lu V (synced to char)", new_vol);

    nvs_close(nvs_handle);  
    return ESP_OK;
}
// 读取NVS中的充满电压//////////////////////////////////////////////////////////////////////////////////////////
esp_err_t ble_nvs_charging_vol_read(uint32_t *out_vol, uint32_t default_vol) {
    // 参数校验
    if (out_vol == NULL) {
        ESP_LOGE(TAG, "Invalid input: out_vol is NULL");
        return ESP_ERR_INVALID_ARG;
    }

    nvs_handle_t nvs_handle;
    // 打开NVS命名空间（只读模式）
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Open NVS namespace failed: 0x%x", err);
        *out_vol = default_vol;  // 打开失败用默认值
        return err;
    }

    // 读取NVS中的充满电压（uint8_t类型）
    err = nvs_get_u32(nvs_handle, NVS_CHARGING_VOLTAGE_KEY, out_vol);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        // 键不存在，使用默认值
        *out_vol = default_vol;
        ESP_LOGW(TAG, "Charging voltage not found in NVS, use default: %lu V", default_vol);
        err = ESP_OK;
    } else if (err != ESP_OK) {
        ESP_LOGE(TAG, "Read charging voltage failed: 0x%x", err);
        *out_vol = default_vol;  // 读取失败用默认值
    } else {
        ESP_LOGI(TAG, "Read charging voltage from NVS: %lu V", *out_vol);
    }

    nvs_close(nvs_handle);
    return err;
}
/////////////////////////////////////////////////////////////////////////////////////////////////
/**
 * @brief  读取NVS中的剩余电池容量（mAh）
 * @param  out_remaining 输出参数：读取到的剩余容量（需提前分配内存）
 * @param  default_remaining 读取失败/未找到时的默认值（如0 mAh）
 * @return esp_err_t 错误码：ESP_OK表示成功（含使用默认值），其他为失败
 */
esp_err_t ble_nvs_remaining_cap_read(uint32_t *out_remaining, uint32_t default_remaining) {
    // 1. 参数合法性校验（避免空指针访问）
    if (out_remaining == NULL) {
        ESP_LOGE(TAG, "Invalid input: out_remaining is NULL");
        return ESP_ERR_INVALID_ARG;
    }

    nvs_handle_t nvs_handle;
    // 2. 打开NVS命名空间（只读模式，与总容量、充电电压共用"ble_cfg"）
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Open NVS namespace failed: 0x%x", err);
        *out_remaining = default_remaining;  // 打开失败时用默认值
        return err;
    }

    // 3. 从NVS读取剩余容量（uint32_t类型，单位：mAh）
    err = nvs_get_u32(nvs_handle, NVS_REMAINING_CAPACITY_KEY, out_remaining);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        // 场景1：NVS中无剩余容量数据（首次上电/未写入过）
        *out_remaining = default_remaining;
        ESP_LOGW(TAG, "Remaining battery capacity not found in NVS, use default: %lu mAh", default_remaining);
        err = ESP_OK;  // 视为“成功使用默认值”，不返回错误
    } else if (err != ESP_OK) {
        // 场景2：读取过程失败（如NVS数据损坏）
        ESP_LOGE(TAG, "Read remaining battery capacity failed: 0x%x", err);
        *out_remaining = default_remaining;  // 读取失败用默认值
    } else {
        // 场景3：读取成功，校验数据合理性（剩余容量不能为负，也不应超过总容量）
        //uint32_t total_cap = 0;
        // // （可选）读取总容量，校验剩余容量≤总容量（避免无效值）
        // esp_err_t total_err = ble_nvs_total_batt_cap_read(&total_cap, 0);
        // if (total_err == ESP_OK && *out_remaining > total_cap && total_cap > 0) {
        //     ESP_LOGW(TAG, "Remaining cap (%lu mAh) > total cap (%lu mAh), use total cap as default", 
        //              *out_remaining, total_cap);
        //     *out_remaining = total_cap;  // 超出总容量时，强制设为总容量
        // }
        ESP_LOGI(TAG, "Read remaining battery capacity from NVS: %lu mAh", *out_remaining);
    }

    // 4. 关闭NVS句柄（必须调用，释放资源）
    nvs_close(nvs_handle);
    return err;
}

/**
 * @brief  写入剩余电池容量到NVS（mAh），并同步到BLE特征缓存
 * @param  new_remaining 待写入的剩余容量（需≤总容量，单位：mAh）
 * @param  char_value 输出参数：同步更新的BLE特征值缓存（确保与NVS数据一致）
 * @return esp_err_t 错误码：ESP_OK表示成功，其他为失败
 */
esp_err_t ble_nvs_remaining_cap_write(uint32_t new_remaining, uint32_t *char_value) {
    // 1. 参数合法性校验
    if (char_value == NULL) {
        ESP_LOGE(TAG, "Invalid input: char_value is NULL");
        return ESP_ERR_INVALID_ARG;
    }

    // 2. 数据合理性校验（剩余容量不能为负，也不应超过总容量）
    // uint32_t total_cap = 0;
    // esp_err_t total_err = ble_nvs_total_batt_cap_read(&total_cap, 0);
    // if (total_err == ESP_OK && total_cap > 0 && new_remaining > total_cap) {
    //     ESP_LOGE(TAG, "Invalid remaining cap: %lu mAh (exceeds total cap %lu mAh)", 
    //              new_remaining, total_cap);
    //     return ESP_ERR_INVALID_ARG;  // 超出总容量时拒绝写入
    // }

    nvs_handle_t nvs_handle;
    // 3. 打开NVS命名空间（可写模式）
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Open NVS namespace failed: 0x%x", err);
        return err;
    }

    // 4. 写入剩余容量到NVS（uint32_t类型）
    err = nvs_set_u32(nvs_handle, NVS_REMAINING_CAPACITY_KEY, new_remaining);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Write remaining battery capacity to NVS failed: 0x%x", err);
        nvs_close(nvs_handle);  // 写入失败，先关闭句柄再返回
        return err;
    }

    // 5. 提交写入（NVS写入需手动commit才生效，否则数据仅在缓存中）
    err = nvs_commit(nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Commit remaining battery capacity failed: 0x%x", err);
        nvs_close(nvs_handle);
        return err;
    }

    // 6. 同步到BLE特征缓存（确保BLE广播/响应的特征值与NVS一致）
    *char_value = new_remaining;
    ESP_LOGI(TAG, "Write remaining battery capacity success: %lu mAh (synced to BLE char)", new_remaining);

    // 7. 关闭NVS句柄
    nvs_close(nvs_handle);
    return ESP_OK;
}
////////////////////////////////////////////////放空电压///////////////////////////
/**
 * @brief  读取NVS中的放空电压（单位：mV，如3200表示3.2V）
 * @param  out_volt 输出参数：读取到的放空电压（需提前分配内存）
 * @param  default_volt 读取失败/未找到时的默认值（如3200mV）
 * @return esp_err_t 错误码：ESP_OK=成功（含使用默认值），其他=失败
 */
esp_err_t ble_nvs_discharging_vol_read(uint32_t *out_volt, uint32_t default_volt) {
    // 1. 参数校验（避免空指针访问崩溃）
    if (out_volt == NULL) {
        ESP_LOGE(TAG, "Invalid input: out_volt is NULL");
        return ESP_ERR_INVALID_ARG;
    }

    nvs_handle_t nvs_handle;
    // 2. 打开NVS命名空间（与其他电池参数共用"ble_cfg"）
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Open NVS namespace failed: 0x%x", err);
        *out_volt = default_volt;  // 打开失败用默认值
        return err;
    }

    // 3. 从NVS读取放空电压（uint32_t类型，单位mV）
    err = nvs_get_u32(nvs_handle, NVS_DISCHARGING_VOLTAGE_KEY, out_volt);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        // 场景1：NVS中无数据（首次上电/未配置）
        *out_volt = default_volt;
        ESP_LOGW(TAG, "Discharging voltage not found in NVS, use default: %lu mV", default_volt);
        err = ESP_OK;
    } else if (err != ESP_OK) {
        // 场景2：读取失败（如NVS数据损坏）
        ESP_LOGE(TAG, "Read discharging voltage failed: 0x%x", err);
        *out_volt = default_volt;
    } 
    // 4. 关闭NVS句柄（释放资源，避免泄漏）
    nvs_close(nvs_handle);
    return err;
}
/**
 * @brief  写入放空电压到NVS（单位：mV），并同步到BLE特征缓存
 * @param  new_volt 待写入的放空电压（需在2500~3800mV范围内）
 * @param  char_value 输出参数：同步更新的BLE特征缓存（确保与NVS一致）
 * @return esp_err_t 错误码：ESP_OK=成功，其他=失败
 */
esp_err_t ble_nvs_discharging_vol_write(uint32_t new_volt, uint32_t *char_value) {
    // 1. 参数校验（空指针直接返回错误）
    if (char_value == NULL) {
        ESP_LOGE(TAG, "Invalid input: char_value is NULL");
        return ESP_ERR_INVALID_ARG;
    }
    nvs_handle_t nvs_handle;
    // 3. 打开NVS命名空间（可写模式）
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Open NVS namespace failed: 0x%x", err);
        return err;
    }

    // 4. 写入NVS（uint32_t类型）
    err = nvs_set_u32(nvs_handle, NVS_DISCHARGING_VOLTAGE_KEY, new_volt);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Write discharging voltage to NVS failed: 0x%x", err);
        nvs_close(nvs_handle);  // 写入失败先关句柄
        return err;
    }

    // 5. 提交写入（NVS必须commit才会持久化，否则重启丢失）
    err = nvs_commit(nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Commit discharging voltage failed: 0x%x", err);
        nvs_close(nvs_handle);
        return err;
    }

    // 6. 同步到BLE特征缓存（确保小程序读取的特征值与NVS一致）
    *char_value = new_volt;
    ESP_LOGI(TAG, "Write discharging voltage success: %lu mV (synced to BLE char)", new_volt);

    // 7. 关闭NVS句柄
    nvs_close(nvs_handle);
    return ESP_OK;
}
/////////////////////////////低容量报警///////////////////////////////////////////////////////////////////////////
/**
 * @brief  读取NVS中的低容量报警阈值（单位：mAh）
 * @param  out_alert 输出参数：读取到的报警阈值（需提前分配内存）
 * @param  default_alert 读取失败/未找到时的默认值（如500mAh）
 * @return esp_err_t 错误码：ESP_OK=成功（含使用默认值），其他=失败
 */
esp_err_t ble_nvs_low_cap_alert_read(uint32_t *out_alert, uint32_t default_alert) {
    // 1. 参数校验
    if (out_alert == NULL) {
        ESP_LOGE(TAG, "Invalid input: out_alert is NULL");
        return ESP_ERR_INVALID_ARG;
    }

    nvs_handle_t nvs_handle;
    // 2. 打开NVS命名空间
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Open NVS namespace failed: 0x%x", err);
        *out_alert = default_alert;
        return err;
    }

    // 3. 读取报警阈值
    err = nvs_get_u32(nvs_handle, NVS_LOW_CAP_ALERT_KEY, out_alert);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        // 场景1：无数据，用默认值
        *out_alert = default_alert;
        ESP_LOGW(TAG, "Low cap alert not found in NVS, use default: %lu mAh", default_alert);
        err = ESP_OK;
    } else if (err != ESP_OK) {
        // 场景2：读取失败
        ESP_LOGE(TAG, "Read low cap alert failed: 0x%x", err);
        *out_alert = default_alert;
    }
    nvs_close(nvs_handle);
    return err;
}

/**
 * @brief  写入低容量报警阈值到NVS（单位：mAh），并同步到BLE特征缓存
 * @param  new_alert 待写入的报警阈值（需满足：100mAh ≤ 阈值 ≤ 总容量80%）
 * @param  char_value 输出参数：同步更新的BLE特征缓存
 * @return esp_err_t 错误码：ESP_OK=成功，其他=失败
 */
esp_err_t ble_nvs_low_cap_alert_write(uint32_t new_alert, uint32_t *char_value) {
    // 1. 参数校验
    if (char_value == NULL) {
        ESP_LOGE(TAG, "Invalid input: char_value is NULL");
        return ESP_ERR_INVALID_ARG;
    }
    nvs_handle_t nvs_handle;
    // 3. 打开NVS命名空间
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Open NVS namespace failed: 0x%x", err);
        return err;
    }

    // 4. 写入NVS
    err = nvs_set_u32(nvs_handle, NVS_LOW_CAP_ALERT_KEY, new_alert);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Write low cap alert to NVS failed: 0x%x", err);
        nvs_close(nvs_handle);
        return err;
    }

    // 5. 提交写入
    err = nvs_commit(nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Commit low cap alert failed: 0x%x", err);
        nvs_close(nvs_handle);
        return err;
    }

    // 6. 同步到BLE特征缓存
    *char_value = new_alert;
    ESP_LOGI(TAG, "Write low cap alert success: %lu mAh (synced to BLE char)", new_alert);

    nvs_close(nvs_handle);
    return ESP_OK;
}



void nvs_data_init(void)
{
    if (xSemaphoreTake(data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    // 1. 读取电池总容量
    ble_nvs_total_batt_cap_read(&sv1_char1_total_batt_cap, 0);
    battery_capvalue=sv1_char1_total_batt_cap;
    // 2. 读取充电电压
    ble_nvs_charging_vol_read(&sv1_char2_charging_vol, 0);
    charge_volvalue=(float)sv1_char2_charging_vol/10.0;
    // 3. 读取放空电压
    ble_nvs_discharging_vol_read(&sv1_char3_discharging_vol, 0);
    discharge_volvalue=(float)sv1_char3_discharging_vol/10.0;
    // 4. 读取剩余电池容量
    ble_nvs_remaining_cap_read(&sv1_char4_remaining_cap, 0);    
    least_capvalue=sv1_char4_remaining_cap;
    // 5. 蓝牙名称
    ble_nvs_name_read(ble_name, "ESP32-HOME");
    esp_ble_gap_set_device_name(ble_name);
    // 6. 读取低容量报警阈值
    ble_nvs_low_cap_alert_read(&sv1_char6_low_cap_alert, 0);
    low_alertvalue=sv1_char6_low_cap_alert;
    ESP_LOGI("初始化NVS数据完成","成功");
    xSemaphoreGive(data_mutex);
    }
    else {
        ESP_LOGE("初始化NVS数据失败","互斥锁超时");
    }
}

