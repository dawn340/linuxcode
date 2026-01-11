#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_system.h"
#include "esp_log.h"
#include "esp_bt.h"
#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "esp_bt_defs.h"
#include "esp_bt_main.h"
#include "esp_gatt_common_api.h"
#include "nvs_flash.h"
#include "driver/gpio.h"
#include "ble_app.h"
#include "nvs.h"
#include "lv_port.h"
#include "lvgl.h"
#include "st7789_driver.h"
#include "lv_demos.h"
#include "demo.h"
#include "lv_conf.h"
#include "lvgl_demo/screens/ui_home.h"

#include "lvgl_demo/ui.h"
#include "screen_switch.h"
#include "./wexcube/wexcube.h"
#include "ina219.h"
#include "ina2199.h"
//这个是最后真实的值，包括小数这些
extern uint32_t battery_capvalue;// 特征1：电池总容量（整数）
extern float charge_volvalue;// 特征2：充电电压（充满电压
extern float discharge_volvalue;// 特征3：放空电压（浮点数）
extern uint32_t least_capvalue;// 特征4：剩余电池容量（整数）
extern uint32_t low_alertvalue;// 特征6：设置低容量报警（整数）
extern char ble_name[40];// 特征5：BLE名称（字符串）

//char1的值电池总容量 xxxxmha
extern char sv1_char1_value[4];
extern char sv1_char2_value[4];
extern char sv1_char3_value[4];
extern char sv1_char4_value[4];

//特征5的值
//存入小数更方便
// 特征1：电池总容量（整数）
extern uint32_t sv1_char1_total_batt_cap;  // 初始化为0，后续从NVS读取
// 特征2：充电电压（充满电压）（浮点数）
extern uint32_t sv1_char2_charging_vol;   // 初始化为0，后续从NVS读取
// 特征3：放空电压（浮点数）
extern uint32_t sv1_char3_discharging_vol; // 初始化为0，后续从NVS读取
// 特征4：剩余电池容量（整数）
extern uint32_t sv1_char4_remaining_cap;   // 初始化为0，后续从NVS读取  

#define LED_GPIO     GPIO_NUM_2
extern SemaphoreHandle_t data_mutex;
extern void Voltage_acquisitiontask(void* pv);

void mytask1(void *pvParameters)
{
    while(1)
    {
        vTaskDelay(pdMS_TO_TICKS(2000));
        printf("电池总容量=%luAh, 充电电压=%.1fV, 放空电压=%.1fV, 剩余电池容量=%luAh, 低容量报警=%luAh\n",battery_capvalue,charge_volvalue,discharge_volvalue,least_capvalue,low_alertvalue);
    }
}
void lvtask(void *pvParameters)
{

    while(1)
    {
        // 1. 优先处理页面切换消息
        screen_msg_t msg;
        if (g_screen_msg_queue != NULL) {
            // 接收消息（超时10ms，不阻塞LVGL核心逻辑）
            if (xQueueReceive(g_screen_msg_queue, &msg, 10 / portTICK_PERIOD_MS) == pdPASS) {
                ESP_LOGI("LV_TASK", "收到页面切换消息：%d", msg);
                // 根据消息类型执行切换（所有操作在LVGL任务中执行）
                switch (msg) {
                    case SCREEN_MSG_UI_SCREEN1:
                        screen_switch_to_ui_Screen1();
                        break;
                    case SCREEN_MSG_TESTDEMO:
                        screen_switch_to_testdemo();
                        break;
                    default:
                        ESP_LOGW("LV_TASK", "未知页面切换消息：%d", msg);
                        break;
                }
            }
        }
        lv_task_handler();
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
void wexcube(void *param) 
{
    uint32_t input_int11 = 0;        
    float input_float22 = 0.0f;  
    float input_float33 = 0.0f;
    uint32_t input_int44 = 0;         
    char input_str55[128] = {0}; 
    
    wex_u8_t actual_value = 0;         // 数值控件缓存
    int current_active_text_id = 0;    // 单个输入激活标记
    const t_sWexCmd *pCmd = NULL;      // WeXCube指令指针
    wex_u8_t storage_flag = 0;        // 存储标志

    while (1) 
    {   
        pCmd = wex_process();  
        if (pCmd->eCmdType == eWexCmd_Connect)
        {
            // if (xSemaphoreTake(data_mutex, 0) == pdTRUE) {
            // 从NVS读取五个参数
            ble_nvs_total_batt_cap_read(&battery_capvalue, 2000);     // 默认2000mAh
            input_int11 = battery_capvalue;
            wex_setText(11, wex_intToStr(input_int11));

            uint32_t tmp32;
            ble_nvs_charging_vol_read(&tmp32, 4200);
            charge_volvalue = tmp32 / 10.0f;  // 转为浮点电压
            input_float22 = charge_volvalue;
            wex_setText(22, wex_floatToStr(input_float22, 2));

            ble_nvs_discharging_vol_read(&tmp32, 3200);
            discharge_volvalue = tmp32 / 10.0f;
            input_float33 = discharge_volvalue;
            wex_setText(33, wex_floatToStr(input_float33, 2));

            ble_nvs_low_cap_alert_read(&least_capvalue, 200);  // 默认200mAh
            input_int44 = least_capvalue;
            wex_setText(44, wex_intToStr(input_int44));

            ble_nvs_name_read(ble_name, "ESP32_BLE");
            strncpy(input_str55, ble_name, sizeof(input_str55)-1);
            wex_setText(55, input_str55);

            ESP_LOGI("WEX_INIT", "初始化加载完成");
            // xSemaphoreGive(data_mutex);
            // }
        }
        //  处理控件点击事件（单个文本输入触发）
        if (pCmd->eCmdType == eWexCmd_Event)
        {
            switch(pCmd->ucCtrlId)
            {
                case 1:
                    ESP_LOGI("WEX_EVENT", "控件1按,等待输入(对应文本控件11)");
                    current_active_text_id = 11;
                    break;
                case 2:
                    ESP_LOGI("WEX_EVENT", "控件1按,等待输入(对应文本控件22)");
                    current_active_text_id = 22;
                    break;
                case 3:
                    ESP_LOGI("WEX_EVENT", "控件1按,等待输入(对应文本控件33)");
                    current_active_text_id = 33;
                    break;
                case 4:
                    ESP_LOGI("WEX_EVENT", "控件1按,等待输入(对应文本控件44)");
                    current_active_text_id = 44;
                    break;
                case 5:
                    ESP_LOGI("WEX_EVENT", "控件1按,等待输入(对应文本控件55)");
                    current_active_text_id = 55;
                    break;  
                case 6:
                    ESP_LOGI("WEX_EVENT", "控件6按下,全部存储到nvs中");
                    storage_flag = 1;
                    break;
                default:
                    ESP_LOGW("WEX_EVENT", "无效控件(ID:%d)", pCmd->ucCtrlId);
                    break;
            }
        }
        // 处理NVS存储逻辑
        if(storage_flag == 1)
        {
            ESP_LOGI("WEX_STORAGE", "保存数据到NVS...");
            if (xSemaphoreTake(data_mutex, 0) == pdTRUE) {
            // 整数电池容量
            ble_nvs_total_batt_cap_write(input_int11, &sv1_char1_value);
            battery_capvalue=sv1_char1_value[3]<<24 | sv1_char1_value[2]<<16 | sv1_char1_value[1]<<8 | sv1_char1_value[0];

            // 充电电压
            uint32_t tmp32 = (uint32_t)(input_float22 * 10);
            ble_nvs_charging_vol_write(tmp32, &sv1_char2_value);
            charge_volvalue=(float)(sv1_char2_value[3]<<24 | sv1_char2_value[2]<<16 | sv1_char2_value[1]<<8 | sv1_char2_value[0])/10.0;

            // 放电电压
            tmp32 = (uint32_t)(input_float33 * 10);
            ble_nvs_discharging_vol_write(tmp32, &sv1_char3_value);
            discharge_volvalue=(float)(sv1_char3_value[3]<<24 | sv1_char3_value[2]<<16 | sv1_char3_value[1]<<8 | sv1_char3_value[0])/10.0;
            // 剩余电池容量
            ble_nvs_remaining_cap_write(input_int44, &sv1_char4_value);
            least_capvalue=sv1_char4_value[3]<<24 | sv1_char4_value[2]<<16 | sv1_char4_value[1]<<8 | sv1_char4_value[0];
            // 蓝牙名称
            ble_nvs_name_write(input_str55, ble_name, sizeof(ble_name));
            esp_ble_gap_set_device_name(ble_name);

            ESP_LOGI("WEX_STORAGE", "所有参数已写入NVS完成");
            storage_flag = 0;
            xSemaphoreGive(data_mutex);
            }
        }
        // 3. 处理文本控件数据
        else if (pCmd->eCmdType == eWexCmd_Text)
        {
            if (current_active_text_id != 0 && pCmd->ucCtrlId == current_active_text_id)
            {
                switch(current_active_text_id)
                {
                    case 11: 
                        input_int11 = atoi(pCmd->pcText);
                        wex_setText(11, wex_intToStr(input_int11));
                        break;
                    case 22:
                        input_float22 = atof(pCmd->pcText);
                        wex_setText(22, wex_floatToStr(input_float22, 2));
                        break;
                    case 33:
                        input_float33 = atof(pCmd->pcText);
                        wex_setText(33, wex_floatToStr(input_float33, 2));
                        break;
                    case 44:
                        input_int44 = atoi(pCmd->pcText);
                        wex_setText(44, wex_intToStr(input_int44));
                        break;
                    case 55:
                        strncpy(input_str55, pCmd->pcText, sizeof(input_str55)-1);
                        input_str55[sizeof(input_str55)-1] = '\0';
                        wex_setText(55, input_str55);
                        break;
                    default:
                        break;
                }
                current_active_text_id = 0;
            }
        }

        // 4. 处理数值控件
        else if (pCmd->eCmdType == eWexCmd_Value)
        {
            actual_value = pCmd->ucValue;
            ESP_LOGI("WEX_VALUE", "收到控件%d数值:%hhu", pCmd->ucCtrlId, actual_value);
        }
        vTaskDelay(pdMS_TO_TICKS(10));  
    }
     
}
void app_main(void)
{
    data_mutex = xSemaphoreCreateMutex();
    if (data_mutex == NULL) {
        ESP_LOGE("APP_MAIN", "创建互斥锁失败！");
    }
    ESP_ERROR_CHECK(nvs_init());
    nvs_data_init();//初始化NVS中的所有数据
    lv_port_init(); 
    st7789_lcd_backlight(1);
    ui_home_screen_init();
    lv_scr_load(ui_home);
    ble_cfg_net_init();
    if (!screen_switch_queue_init()) {
    ESP_LOGE("APP_MAIN", "消息队列初始化失败，页面切换功能异常");
    }
    wex_init();
    wex_start();
    xTaskCreatePinnedToCore(mytask1, "mytask1", 4096, NULL, 2, NULL, 0);//无
    xTaskCreatePinnedToCore(lvtask, "lvtask", 4096*2, NULL, 3, NULL, 0);//lvgl
    xTaskCreatePinnedToCore(wexcube, "wexcube_update",4096,NULL,2,NULL,0);//小程序
    xTaskCreatePinnedToCore(Voltage_acquisitiontask, "Voltage_acquisitiontask",4096,NULL,3,NULL,0);//电压采集任务
}