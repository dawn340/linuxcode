#ifndef __KEY_H__
#define __KEY_H__

#include "lvgl.h"
#include "driver/gpio.h"

/**
 * @brief 初始化按键GPIO引脚
 */
void key_gpio_init(void);

/**
 * @brief 读取按键状态并映射到LVGL按键值
 * @param indev_drv 输入设备驱动指针
 * @param data 输入数据结构体指针
 */
void key_read(struct _lv_indev_drv_t* indev_drv, lv_indev_data_t* data);
void key_reset_all_states(void) ;

typedef enum {
    PAGE_TYPE_LIST,       // 列表页（testdemo）
    PAGE_TYPE_SPINBOX,    // spinbox配置页
    PAGE_TYPE_OTHER       // 其他页面（预留）
} page_type_t;

extern page_type_t g_current_page_type;
extern int g_current_spinbox_idx;

// 声明spinbox页输入组（从demo.c引入）
extern lv_group_t *current_spinbox_group;

// 声明spinbox页面映射数组（从demo.c引入）
// extern spinbox_page_t spinbox_pages[5];

#endif