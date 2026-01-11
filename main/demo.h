#ifndef DEMO_H_
#define DEMO_H_
#include "lvgl.h"

lv_obj_t * testdemo(void);
void switch_to_ui_screen1(void);
void switch_to_testdemo(void);
void testdemo_screen_destroy(void);
// 2. spinbox页面结构体（包含页面元素和回调函数）
typedef struct {
    const char *page_name;        // 页面名称（如“电池总容量”）
    lv_obj_t *spinbox;            // 页面的spinbox控件
    lv_obj_t *btn_exit;           // 退出按钮
    lv_obj_t *btn_confirm;        // 确认按钮
    void (*save_cb)(int value);   // 保存数值的回调函数
} spinbox_page_t;
extern spinbox_page_t spinbox_pages[6];
extern lv_group_t *current_spinbox_group;
extern int g_current_spinbox_idx;
// 声明页面切换函数
// void item_switch_screen(const char *item_text);
void init_spinbox_group(spinbox_page_t *page);
void trigger_button_click(lv_obj_t *btn, const spinbox_page_t *page);

#endif /* DEMO_H_ */