/*
 * lv_port.c - ESP32平台上LVGL图形库的移植文件
 * 该文件主要实现了LVGL图形库与ST7789显示屏的接口适配
 */
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "esp_log.h"
#include "st7789_driver.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "lv_port.h"
#include "esp_log.h"
#include "stdio.h"
#include "string.h"
#include "lv_conf.h"
#include "key.h"
#include "lv_conf.h"
#define KEY_UP_GPIO    0//上键
#define KEY_DOWN_GPIO  1//下键
#define KEY_ENTER_GPIO 2//确认键

// 日志标签
#define TAG    "lv_port"

lv_group_t *menu_group;
lv_indev_t *indev_keypad;
// LCD屏幕尺寸定义
#define LCD_WIDTH   172
#define LCD_HEIGHT  320
lv_color_t *disp1 = NULL;
// 显示驱动实例
static lv_disp_drv_t     disp_drv;

/**
 * @brief 显示刷新完成回调函数
 * @param param 用户参数，此处为显示驱动指针
 */
void lv_flush_done_cb(void* param)
{
    // 通知LVGL显示刷新完成
    lv_disp_flush_ready(&disp_drv);

}

/**
 * @brief 显示刷新函数
 * @param disp_drv 显示驱动指针
 * @param area 要刷新的区域
 * @param color_p 颜色数据指针
 */
void disp_flush(struct _lv_disp_drv_t * disp_drv, const lv_area_t * area, lv_color_t * color_p)
{
    // 调用ST7789驱动的刷新函数，注意这里对x坐标进行了偏移(+40)
    st7789_flush(area->x1+33,area->x2+33+1,area->y1,area->y2+1,color_p);


}

/**
 * @brief 初始化LVGL显示驱动
 */
void lv_disp_init(void)
{
    static lv_disp_draw_buf_t   disp_buf;
    // 计算显示缓冲区大小
    const size_t disp_buf_size = LCD_WIDTH * 20; 
    // 分配显示缓冲区内存(使用内部RAM和DMA功能)
    disp1=heap_caps_malloc(disp_buf_size*sizeof(lv_color_t),MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA);
    //lv_color_t *disp2=heap_caps_malloc(disp_buf_size*sizeof(lv_color_t),MALLOC_CAP_INTERNAL|MALLOC_CAP_DMA);
    // 检查内存分配是否成功
    if (!disp1)
    {
        ESP_LOGE(TAG, "disp buff malloc fail!");
        return;
        
    }
    // 初始化显示缓冲区(单缓冲模式)
    lv_disp_draw_buf_init(&disp_buf,disp1,NULL,disp_buf_size);

    // 初始化显示驱动
    lv_disp_drv_init(&disp_drv);

    // 设置显示分辨率
    disp_drv.hor_res=LCD_WIDTH;
    disp_drv.ver_res=LCD_HEIGHT;
    // 设置显示缓冲区
    disp_drv.draw_buf=&disp_buf;
    // 设置刷新回调函数
    disp_drv.flush_cb=disp_flush;
    // 注册显示驱动
    lv_disp_drv_register(&disp_drv);
}
/**
 * @brief 释放LVGL显示驱动占用的内存
 */
void lv_disp_deinit(void) {
    if (disp1) {
        heap_caps_free(disp1);
        disp1 = NULL;
    }
}
/**
 * @brief 输入设备读取函数
 * @param indev_drv 输入设备驱动指针
 * @param data 输入数据结构体指针
 */
void IRAM_ATTR indev_read(struct _lv_indev_drv_t*indev_drv,lv_indev_data_t*data)
{
    // 调用key.c中实现的按键读取函数
    key_read(indev_drv, data);
    if(data->state==LV_INDEV_STATE_PR)
    {
        
    }
}


/**
 * @brief 初始化LVGL输入设备
 */
void lv_indev_init(void) {
    static lv_indev_drv_t indev_drv;
    // 1. 先初始化硬件：按键GPIO（最优先，确保硬件就绪）
    key_gpio_init();

    // 2. 创建输入组（软件准备：提前创建组，后续关联设备）
    menu_group = lv_group_create();
    if(!menu_group)
    {
        ESP_LOGE(TAG, "menu_group create fail!");
    }
    lv_group_set_wrap(menu_group, true);  // 焦点循环
    // lv_group_set_default(menu_group);  // 非必需，单个组可省略

    // 3. 初始化输入设备驱动结构体
    lv_indev_drv_init(&indev_drv);
    indev_drv.type = LV_INDEV_TYPE_KEYPAD;  // 设置设备类型
    indev_drv.read_cb = key_read;           // 绑定读取回调

    // 4. 注册输入设备（此时LVGL开始调用read_cb，但GPIO已初始化）
    indev_keypad = lv_indev_drv_register(&indev_drv);

    // 5. 关联输入设备与组（设备注册后再绑定，确保indev_keypad有效）
    lv_indev_set_group(indev_keypad, menu_group);
}
    
//创建键盘组


/**
 * @brief 初始化ST7789显示屏硬件
 */
void st7789_hw_init(void)
{
    // 配置ST7789显示屏参数
    st7789_cfg_t st7789_config={
    .bl=GPIO_NUM_22,    // 背光控制引脚
    .clk=GPIO_NUM_7,    // 时钟引脚
    .cs=GPIO_NUM_14,    // 片选引脚
    .dc=GPIO_NUM_15,    // 数据/命令引脚
    .mosi=GPIO_NUM_6,   // 数据输出引脚
    .rst=GPIO_NUM_21,   // 复位引脚
    .spi_fre=40*1000*1000,  // SPI时钟频率(40MHz)
    .height=LCD_HEIGHT, // 屏幕高度
    .width=LCD_WIDTH,   // 屏幕宽度
    .spin=0,            // SPI端口号
    .done_cb=lv_flush_done_cb,  // 刷新完成回调函数
    .cb_param=&disp_drv,        // 回调函数参数
};
    // 调用驱动初始化函数
    st7789_driver_hw_init(&st7789_config);
    // 设置显示旋转角度(270度)
    lv_disp_set_rotation(lv_disp_get_default(), LV_DISP_ROT_NONE);
}



/**
 * @brief LVGL定时器回调函数
 * @param arg 用户参数，此处为定时器间隔
 */
void lv_timer_cb(void* arg)
{
    // 获取定时器间隔
    uint32_t tick_interval=*((uint32_t*)arg);
    // 通知LVGL时间更新
    lv_tick_inc(tick_interval);

}

/**
 * @brief 初始化LVGL系统时钟
 */
void lv_tick_init(void)
{
    // 定义定时器间隔为5ms
    static uint32_t tick_interval=5;
    // 配置ESP定时器参数
    const esp_timer_create_args_t arg=
    {
        .arg= &tick_interval,        // 传递给回调函数的参数
        .callback=lv_timer_cb,      // 定时器回调函数
        .name="",                   // 定时器名称
        .dispatch_method=ESP_TIMER_TASK,  // 分发方法
        .skip_unhandled_events=true,      // 跳过未处理的事件
    };
    // 创建定时器
    esp_timer_handle_t timer_handle;
    esp_timer_create(&arg,&timer_handle);
    // 启动周期性定时器(单位:微秒)
    esp_timer_start_periodic(timer_handle,tick_interval*1000);
}

/**
 * @brief 总体初始化函数
 * 初始化LVGL及其相关硬件
 */
void lv_port_init(void)
{
    // 初始化LVGL库
    lv_init();
    // 初始化ST7789显示屏硬件
    st7789_hw_init();
    // 初始化LVGL显示驱动
    lv_disp_init();
    // 初始化LVGL输入设备
    lv_indev_init();
    // 初始化LVGL系统时钟
    lv_tick_init();
}
