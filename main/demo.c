#include "demo.h"
#include <stdio.h>
#include "lvgl.h"
#include "lv_port.h"   // 引入group声明
#include <stdint.h>
#include "esp_log.h"
#include "lvgl_demo/ui.h"
#include "key.h"
#include "screen_switch.h"
#include "esp_timer.h"
#include "stdio.h"
#include "string.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ble_app.h"
#include "esp_log.h"
char battery_cap[30]="0";
char charge_vol[30]="0";
char discharge_vol[30]="0";
char least_cap[30]="0";
char low_alert[30]="0";

uint32_t battery_capvalue=0;
float charge_volvalue=0;
float discharge_volvalue=0;
uint32_t least_capvalue=0;
uint32_t low_alertvalue=0;

extern SemaphoreHandle_t data_mutex;//数据互斥锁

extern bool g_block_key_event;
void spinbox_pages_init_single(int idx) ;
static void btn_exit_click_cb(lv_event_t *e);
static void btn_confirm_click_cb(lv_event_t *e);
extern lv_group_t *menu_group;
lv_obj_t *scr_testdemo = NULL;  // 静态指针，保存独立屏幕对象
lv_obj_t *list;
page_type_t g_current_page_type = PAGE_TYPE_OTHER;  // 默认列表页
int g_current_spinbox_idx = -1;                    // 默认无选中的spinbox页
static void list_item_event_cb(lv_event_t *event) 
{ 
    if(event == NULL) return;
    lv_event_code_t code = lv_event_get_code(event); // 获取对象产生的事件码
    lv_obj_t* obj = lv_event_get_target(event);  // 获取产生事件的对象
    const char *item_text = lv_list_get_btn_text(list, obj);
    for (int i = 0; i < 6; i++) {
        if (strcmp(item_text, spinbox_pages[i].page_name) == 0) {
            // 若页面未初始化（控件指针为NULL），先初始化
            if (spinbox_pages[i].spinbox == NULL) {
                // 根据索引初始化对应页面
                switch (i) {
                    case 1: ui_settVtotal_screen_init(); break;  // 电池总容量
                    case 2: ui_setfullV_screen_init(); break;   // 充满电压
                    case 3: ui_setfkV_screen_init(); break;// 放空电压
                    case 4: ui_leastV_screen_init(); break;    // 剩余容量
                    case 5: ui_setlowVwarn_screen_init(); break;    // 低容量报警
                }
                // 初始化后，更新数组对应项的控件指针
                spinbox_pages_init_single(i);  // 单独实现单个页面的指针赋值
            }

            // 后续切换页面逻辑...
            item_switch_screen(item_text);
            break;
        }
    }

}

lv_obj_t *testdemo(void) {
    if (scr_testdemo == NULL) {
        // 1. 创建独立屏幕（与ui_Screen1一致，用lv_obj_create(NULL)）
        scr_testdemo = lv_obj_create(NULL);
        lv_obj_clear_flag(scr_testdemo, LV_OBJ_FLAG_SCROLLABLE);  // 禁止屏幕滚动（可选）
        
        lv_obj_set_style_bg_opa(scr_testdemo, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

        // 3. 添加屏幕销毁事件（与ui_Screen1一致，切换时释放资源）
        lv_obj_add_event_cb(scr_testdemo, scr_unloaded_delete_cb, LV_EVENT_SCREEN_UNLOADED, NULL);

        // 4. 创建列表控件（原有逻辑保留）
        list = lv_list_create(scr_testdemo);  // 父对象改为scr_testdemo（独立屏幕）
        lv_obj_add_flag(list, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
        lv_obj_set_size(list, 172, 320);
        lv_obj_align(list, LV_ALIGN_CENTER, 0, 0);  // 列表居中
        lv_obj_set_style_text_font(list, &ui_font_Fontregular14, LV_PART_MAIN | LV_STATE_DEFAULT);
        // 5. 添加列表项并加入输入组
        lv_obj_t *item0 = lv_list_add_btn(list, NULL, "设置");//ah
        lv_obj_t *item1 = lv_list_add_btn(list, NULL, "电池总容量");//ah
        lv_obj_t *item2 = lv_list_add_btn(list, NULL, "充满电压");//V
        lv_obj_t *item3 = lv_list_add_btn(list, NULL, "放空电压");//v
        lv_obj_t *item4 = lv_list_add_btn(list, NULL, "剩余容量");//ah
        lv_obj_t *item5 = lv_list_add_btn(list, NULL, "低容量报警");//ah
        lv_obj_clear_flag(item0, LV_OBJ_FLAG_CLICKABLE);   // 禁止点击
        lv_obj_clear_state(item0, LV_STATE_FOCUSED);

        lv_obj_add_flag(item1, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(item2, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(item3, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(item4, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_flag(item5, LV_OBJ_FLAG_CLICKABLE);

        lv_group_add_obj(menu_group, item0);
        lv_group_add_obj(menu_group, item1);
        lv_group_add_obj(menu_group, item2);
        lv_group_add_obj(menu_group, item3);
        lv_group_add_obj(menu_group, item4);
        lv_group_add_obj(menu_group, item5);
        // 6. 设置列表焦点样式
        lv_obj_set_style_bg_color(list, lv_color_hex(0x0066CC), LV_PART_MAIN | LV_STATE_FOCUSED);
        lv_obj_set_style_text_color(list, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_FOCUSED);
        lv_obj_set_style_bg_opa(list, 255, LV_PART_MAIN | LV_STATE_FOCUSED );

        // 7. 绑定列表项点击事件（用于切换到ui_Screen1）
        lv_obj_add_event_cb(item1, list_item_event_cb, LV_EVENT_CLICKED , NULL);
        lv_obj_add_event_cb(item2, list_item_event_cb, LV_EVENT_CLICKED , NULL);
        lv_obj_add_event_cb(item3, list_item_event_cb, LV_EVENT_CLICKED , NULL);
        lv_obj_add_event_cb(item4, list_item_event_cb, LV_EVENT_CLICKED , NULL);
        lv_obj_add_event_cb(item5, list_item_event_cb, LV_EVENT_CLICKED , NULL);

        // 8. 设置初始焦点
        lv_group_focus_obj(item0);
    }
    return scr_testdemo;  // 返回独立屏幕对象
}
// 销毁独立屏幕（与ui_Screen1一致，切换时调用）
void testdemo_screen_destroy(void) {
    if (scr_testdemo) {
        lv_obj_del(scr_testdemo);  // 删除屏幕
        scr_testdemo = NULL;       // 重置指针，避免野指针
        ESP_LOGI("SCREEN", "testdemo屏幕已销毁");
    }
}

// 切换到UI工具生成的屏幕：ui_Screen1
void switch_to_ui_screen1(void) {
  if(!lv_is_initialized()) return;// 检查LVGL是否初始化
    // 1. 若ui_Screen1未初始化，先初始化
    if (ui_home == NULL) {
        ui_home_screen_init();  // 调用UI工具生成的初始化函数
    }
    // 2. 安全切换（空指针检查）
    if (ui_home != NULL) {
        lv_disp_load_scr(ui_home);
        ESP_LOGI("SCREEN", "切换到UI工具生成屏幕：ui_home");
    } else {
        ESP_LOGE("SCREEN", "ui_home初始化失败，切换失败");
    }
}

// 切换到自己编写的屏幕：testdemo
// demo.c 中 switch_to_testdemo 函数补充
void switch_to_testdemo(void) {
    lv_obj_t *scr = testdemo();
    if (scr == NULL) return;

    lv_disp_load_scr(scr);
    // 2. 同步页面状态：切换为列表页
    g_current_page_type = PAGE_TYPE_LIST;
    g_current_spinbox_idx = -1;  // 重置spinbox索引

    // 3. 切换输入组：绑定回列表页的menu_group
    lv_indev_t *key_indev = lv_indev_get_next(NULL);
    if (key_indev != NULL && menu_group != NULL) {
        lv_indev_set_group(key_indev, menu_group);
    }
        // 重新设置初始焦点（可选，按需保留）
        vTaskDelay(pdMS_TO_TICKS(20));
    if (menu_group != NULL && list != NULL) {
        lv_obj_t *first_item = lv_obj_get_child(list, 0);
        if (first_item != NULL) {
            lv_group_focus_obj(first_item);  // 重新聚焦，此时无异常状态
        }
    }
}


//char1的值电池总容量
extern char sv1_char1_value[4];
//char2的值
extern char sv1_char2_value[4];
//特征3的值
extern char sv1_char3_value[4];
//特征4的值
extern char sv1_char4_value[4];
//特征6的值
extern char sv1_char6_value[4];
/////////////////////spinbox相关///////////////////////////////////////////////////////////////////////////////////////////////////////
// 页面1：电池总容量
static void battery_cap_save_cb(uint32_t value) {
    if(xSemaphoreTake(data_mutex, 0) == pdTRUE){//获取数据互斥锁
    battery_capvalue=value;
    ESP_LOGI("SPINBOX", "保存电池总容量：%luAh", battery_capvalue);

    sprintf(battery_cap,"%luAh",value);
    lv_label_set_text(ui_Vtotal,battery_cap);
    ble_nvs_total_batt_cap_write(value,sv1_char1_value);
    xSemaphoreGive(data_mutex);//释放数据互斥锁
    }
    // 此处添加实际保存逻辑（如写入NVS）
}

// 页面2：充满电压
static void charge_vol_save_cb(uint32_t value) {
    if(xSemaphoreTake(data_mutex, 0) == pdTRUE){//获取数据互斥锁
    charge_volvalue=(float)value/10.0;
    ESP_LOGI("SPINBOX", "保存充满电压：%.1fV", charge_volvalue);
    sprintf(charge_vol,"%.1fV",(float)value/10.0);
    lv_label_set_text(ui_FullV,charge_vol);
    ble_nvs_charging_vol_write(value,sv1_char2_value);
    // 此处添加实际保存逻辑（如写入NVS）
    xSemaphoreGive(data_mutex);//释放数据互斥锁
    }
}

// 页面3：放空电压
static void discharge_vol_save_cb(uint32_t value) {
    if(xSemaphoreTake(data_mutex, 0) == pdTRUE){//获取数据互斥锁    
    discharge_volvalue=(float)value/10.0;
    ESP_LOGI("SPINBOX", "保存放空电压：%.1fV", discharge_volvalue);
    sprintf(discharge_vol,"%.1fV",discharge_volvalue);
    lv_label_set_text(ui_fkV,discharge_vol);
    ble_nvs_discharging_vol_write(value,sv1_char3_value);
    // 此处添加实际保存逻辑（如写入NVS）
    xSemaphoreGive(data_mutex);//释放数据互斥锁
    }
}

// 页面4：剩余容量
static void least_cap_save_cb(uint32_t value) {
    if(xSemaphoreTake(data_mutex, 0) == pdTRUE){//获取数据互斥锁
    least_capvalue=value;
    ESP_LOGI("SPINBOX", "保存剩余容量：%luAh", least_capvalue);
    sprintf(least_cap,"%luAh",value);
    lv_label_set_text(ui_shengyu,least_cap);
    ble_nvs_remaining_cap_write(value,sv1_char4_value);
    // 此处添加实际保存逻辑（如写入NVS）
    xSemaphoreGive(data_mutex);//释放数据互斥锁
    }
}

// 页面5：低容量报警
static void low_alert_save_cb(uint32_t value) {
    if(xSemaphoreTake(data_mutex, 0) == pdTRUE){//获取数据互斥锁
    low_alertvalue=value;
    ESP_LOGI("SPINBOX", "保存低容量报警值：%luAh", low_alertvalue);
    sprintf(low_alert,"%luAh",value);
    lv_label_set_text(ui_lowcapacity,low_alert);
    ble_nvs_low_cap_alert_write(value,sv1_char6_value);
    xSemaphoreGive(data_mutex);//释放数据互斥锁
    }
    // 此处添加实际保存逻辑（如写入NVS）
}
spinbox_page_t spinbox_pages[6] = {
    {
        .page_name = " ",
        .spinbox = NULL,//ui_Spinbox2,  // 替换为实际spinbox对象
        .btn_exit =NULL,// ui_Button1,  // 替换为实际退出按钮
        .btn_confirm =NULL,// ui_Button2, // 替换为实际确认按钮
        .save_cb = NULL
    },
    {
        .page_name = "电池总容量",
        .spinbox = NULL,//ui_Spinbox2,  // 替换为实际spinbox对象
        .btn_exit =NULL,// ui_Button1,  // 替换为实际退出按钮
        .btn_confirm =NULL,// ui_Button2, // 替换为实际确认按钮
        .save_cb = battery_cap_save_cb
    },
    {
        .page_name = "充满电压",
        .spinbox =NULL,// ui_Spinbox1,  // 替换为第2个页面的spinbox
        .btn_exit =NULL,// ui_Button4,
        .btn_confirm =NULL,// ui_Button3,
        .save_cb = charge_vol_save_cb
    },
    {
        .page_name = "放空电压",
        .spinbox =NULL,// ui_Spinbox3,
        .btn_exit =NULL,// ui_Button6,
        .btn_confirm =NULL,// ui_Button5,
        .save_cb = discharge_vol_save_cb
    },
    {
        .page_name = "剩余容量",
        .spinbox =NULL,// ui_Spinbox4,
        .btn_exit =NULL,// ui_Button8,
        .btn_confirm =NULL,// ui_Button7,
        .save_cb = least_cap_save_cb
    },
    {
        .page_name = "低容量报警",
        .spinbox =NULL,// ui_Spinbox5,
        .btn_exit =NULL,// ui_Button10,
        .btn_confirm =NULL,// ui_Button9,
        .save_cb = low_alert_save_cb
    }
};
void spinbox_btn_event_init(void);
void spinbox_pages_init_single(int idx) {
    switch (idx) {
        // case 0:  // 电池总容量
        //     spinbox_pages[0].spinbox = ui_Spinbox2;
        //     spinbox_pages[0].btn_exit = ui_Button1;
        //     spinbox_pages[0].btn_confirm = ui_Button2;
        //     break;
        case 1:  // 电池总容量
            spinbox_pages[1].spinbox = ui_Spinbox2;
            spinbox_pages[1].btn_exit = ui_Button1;
            spinbox_pages[1].btn_confirm = ui_Button2;
            break;
        case 2:  // 充满电压
            spinbox_pages[2].spinbox = ui_Spinbox1;
            spinbox_pages[2].btn_exit = ui_Button4;
            spinbox_pages[2].btn_confirm = ui_Button3;
            break;
        case 3:     // 放空电压
            spinbox_pages[3].spinbox = ui_Spinbox3;
            spinbox_pages[3].btn_exit = ui_Button6;
            spinbox_pages[3].btn_confirm = ui_Button5;
            break;
        case 4:  // 剩余容量
            spinbox_pages[4].spinbox = ui_Spinbox4;
            spinbox_pages[4].btn_exit = ui_Button8;
            spinbox_pages[4].btn_confirm = ui_Button7;
            break;
        case 5:  // 低容量报警
            spinbox_pages[5].spinbox = ui_Spinbox5;
            spinbox_pages[5].btn_exit = ui_Button10;
            spinbox_pages[5].btn_confirm = ui_Button9;
            break;
    }
    ESP_LOGI("DEMO", "spinbox_pages 第%d项初始化完成", idx);
    spinbox_btn_event_init();
}
lv_group_t *current_spinbox_group = NULL;  // 当前spinbox页面的输入组
void init_spinbox_group(spinbox_page_t *page) {
    if (current_spinbox_group) lv_group_del(current_spinbox_group);
    current_spinbox_group = lv_group_create();
    
    // 添加控件到输入组（顺序：spinbox → 退出按钮 → 确认按钮）
    lv_group_add_obj(current_spinbox_group, page->spinbox);
    lv_group_add_obj(current_spinbox_group, page->btn_exit);
    lv_group_add_obj(current_spinbox_group, page->btn_confirm);
    
    // 绑定按键输入设备（核心修复：确保绑定到当前spinbox输入组）
    lv_indev_t *key_indev = lv_indev_get_next(NULL);
    if (key_indev == NULL) {
        ESP_LOGE("SPINBOX", "获取按键输入设备失败");
    } else {
        lv_indev_set_group(key_indev, current_spinbox_group);
        lv_obj_refresh_style(page->spinbox, LV_PART_MAIN, LV_STYLE_PROP_ALL);
        ESP_LOGI("SPINBOX", "输入组已绑定按键设备，焦点初始在spinbox");
    }
    
    // 初始焦点在spinbox
    lv_group_focus_obj(page->spinbox);
}
// 触发按钮点击事件（复用逻辑）
void trigger_button_click(lv_obj_t *btn, const spinbox_page_t *page) {
    if (btn == page->btn_exit || btn == page->btn_confirm) {
        // 关键1：立即阻断按键事件传递
        g_block_key_event = true;
        
        // 执行原有逻辑（保存/返回）
        if (btn == page->btn_confirm) {
            int value = lv_spinbox_get_value(page->spinbox);
            page->save_cb(value);
        }
        ESP_LOGI("SPINBOX", "按钮点击，阻断按键事件，返回列表页");
        
        // 切换页面（返回列表页）
        switch_to_testdemo();
        return;
    }
}

void spinbox_btn_event_init(void) {
    lv_color_t focus_bg = lv_color_hex(0x000000);   // 聚焦时背景色
    lv_color_t focus_text = lv_color_hex(0xffffff); // 聚焦时文本色
    lv_color_t default_bg = lv_color_hex(0x0066CC);  // 默认背景色
    lv_color_t default_text = lv_color_hex(0xffffff);// 默认文本色
    for (int i = 1; i < 6; i++) {
        spinbox_page_t *page = &spinbox_pages[i];
        if (page->btn_exit == NULL || page->btn_confirm == NULL) continue;
           // --------------------------
        // 1. 退出按钮（btn_exit）设置聚焦样式
        // --------------------------
        // 默认状态样式（可选，若已有默认样式可省略）
        lv_obj_set_style_bg_color(page->btn_exit, default_bg, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(page->btn_exit, default_text, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(page->btn_exit, 255, LV_PART_MAIN | LV_STATE_DEFAULT); // 背景不透明

        // 聚焦状态样式（核心：选中时的效果）
        lv_obj_set_style_bg_color(page->btn_exit, focus_bg, LV_PART_MAIN | LV_STATE_FOCUSED);
        lv_obj_set_style_text_color(page->btn_exit, focus_text, LV_PART_MAIN | LV_STATE_FOCUSED);
        lv_obj_set_style_bg_opa(page->btn_exit, 255, LV_PART_MAIN | LV_STATE_FOCUSED); // 聚焦时背景不透明

        // --------------------------
        // 2. 确认按钮（btn_confirm）设置聚焦样式
        // --------------------------
        // 默认状态样式（与退出按钮保持一致）
        lv_obj_set_style_bg_color(page->btn_confirm, default_bg, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_text_color(page->btn_confirm, default_text, LV_PART_MAIN | LV_STATE_DEFAULT);
        lv_obj_set_style_bg_opa(page->btn_confirm, 255, LV_PART_MAIN | LV_STATE_DEFAULT);

        // 聚焦状态样式（与退出按钮保持一致，视觉统一）
        lv_obj_set_style_bg_color(page->btn_confirm, focus_bg, LV_PART_MAIN | LV_STATE_FOCUSED);
        lv_obj_set_style_text_color(page->btn_confirm, focus_text, LV_PART_MAIN | LV_STATE_FOCUSED);
        lv_obj_set_style_bg_opa(page->btn_confirm, 255, LV_PART_MAIN | LV_STATE_FOCUSED);
        // 绑定退出按钮事件（传递页面索引）
        lv_obj_add_event_cb(page->btn_exit, btn_exit_click_cb, LV_EVENT_CLICKED, (void*)i);
        // 绑定确认按钮事件（传递页面索引）
        lv_obj_add_event_cb(page->btn_confirm, btn_confirm_click_cb, LV_EVENT_CLICKED, (void*)i);
        

    }
    ESP_LOGI("DEMO", "spinbox页面按钮事件初始化完成");
}

// 退出按钮回调：返回列表页
static void btn_exit_click_cb(lv_event_t *e) {
    int idx = (int)lv_event_get_user_data(e);
    ESP_LOGI("SPINBOX", "第%d页退出按钮点击，返回列表页", idx);
    switch_to_testdemo();
}

// 确认按钮回调：保存数值+返回列表页
static void btn_confirm_click_cb(lv_event_t *e) {
    int idx = (int)lv_event_get_user_data(e);
    spinbox_page_t *page = &spinbox_pages[idx];
    if (page->spinbox == NULL || page->save_cb == NULL) return;

    // 调用保存回调
    int value = lv_spinbox_get_value(page->spinbox);
    page->save_cb(value);
    // 返回列表页
    switch_to_testdemo();
}

#include "lvgl.h"

static lv_obj_t * battery_bar;
static lv_obj_t * lightning_icon;
static lv_anim_t  anim;

/* 动画执行回调：更新高度与颜色 */
static void anim_cb(void * var, int32_t v)
{
    lv_obj_t * bar = var;
    lv_obj_set_height(bar, v);

    /* 根据电量比例改变颜色 */
    int percent = (v - 10) * 100 / (110 - 10);
    if(percent < 20){
        lv_obj_set_style_bg_color(bar, lv_palette_main(LV_PALETTE_RED), 0);
    }else if(percent < 60){
        lv_obj_set_style_bg_color(bar, lv_palette_main(LV_PALETTE_YELLOW), 0);
    }else{
        lv_obj_set_style_bg_color(bar, lv_palette_main(LV_PALETTE_GREEN), 0);
    }
}


