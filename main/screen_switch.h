#ifndef SCREEN_SWITCH_H
#define SCREEN_SWITCH_H

#include "freertos/FreeRTOS.h"  // FreeRTOS核心类型定义
#include "freertos/queue.h"     // QueueHandle_t定义
#include "lvgl.h"               // LVGL核心头文件
#include "lvgl_demo/ui.h"       // UI工具生成的屏幕声明
// 1. 页面切换消息类型（涵盖所有需要切换的页面）
typedef enum {
    SCREEN_MSG_UI_SCREEN1,  // 切换到UI工具生成的页面
    SCREEN_MSG_TESTDEMO     // 切换到自己编写的页面
} screen_msg_t;

// 页面映射结构体：列表项索引对应到具体页面
typedef struct {
    const char *item_name;       // 列表项显示的名称（如"剩余容量"）
    void (*init_screen)(void);   // 页面初始化函数（如ui_leastV_screen_init）
    void (*destroy_screen)(void);// 页面销毁函数（如ui_leastV_screen_destroy）
    lv_obj_t **screen_obj;       // 页面对象指针的指针（如&ui_leastV）
} screen_map_t;
//页面切换函数
void item_switch_screen(const char *item_text);
// 声明5个页面的映射数组（根据你的实际页面补充）
extern const screen_map_t screen_map[5];
// 2. 全局消息队列句柄（供其他文件调用）
extern QueueHandle_t g_screen_msg_queue;

// 3. 页面切换函数声明
/**
 * 切换到ui_Screen1（UI工具生成页面）
 * 自带多层指针有效性检查，避免无效指针崩溃
 */
void screen_switch_to_ui_Screen1(void);

/**
 * 切换到testdemo（自己编写页面）
 * 自带多层指针有效性检查，避免无效指针崩溃
 */
void screen_switch_to_testdemo(void);

/**
 * 判断当前是否为目标页面
 * @param target_screen 目标页面指针（如ui_Screen1、testdemo()返回值）
 * @return true：当前是目标页面；false：不是/页面无效
 */
bool screen_is_current(lv_obj_t *target_screen);

/**
 * 初始化页面切换消息队列
 * @return true：初始化成功；false：初始化失败
 */
bool screen_switch_queue_init(void);
void item_switch_screen(const char *item_text) ;

#endif // SCREEN_SWITCH_H