#include "key.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "lvgl.h"
#include "lvgl_demo/ui.h"
#include "demo.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "screen_switch.h"
#include "demo.h"
// 新增：全局标志位，用于控制事件传递
bool g_block_key_event = false;
// 1. 新增：按键引脚定义（增加返回键GPIO_NUM_3）
#define KEY_UP_GPIO       GPIO_NUM_0    // 方向键上
#define KEY_DOWN_GPIO     GPIO_NUM_1   // 方向键下
#define KEY_ENTER_GPIO    GPIO_NUM_2   // 确认键
#define KEY_BACK_GPIO     GPIO_NUM_3  // 新增：返回键   
extern lv_group_t* menu_group;
// 2. 新增：长按阈值（可调整，单位ms）
#define KEY_DEBOUNCE_TIME 50
#define LONG_PRESS_THRESHOLD 1500  // 确认键长按判定时间：1秒
#define TAG "KEY"
// 全局变量：手动维护当前spinbox的光标位置（0开始）
static uint32_t g_spinbox_cursor_pos = 0;
// 全局变量：记录当前spinbox的文本长度（用于边界判断）
static uint32_t g_spinbox_text_len = 7;  // 默认初始长度（如"1234"，可根据实际调整）
// 3. 新增：按键状态结构体扩展（增加长按相关成员）
typedef struct {
    uint32_t last_time;
    uint8_t last_state;
    uint8_t stable_state;
    bool pressed_handled;
    uint32_t press_start_time;
    bool long_press_triggered;
    bool short_press_triggered;
    bool released_once;
} key_state_t;

static key_state_t key_states[] = {
    {0, 1, 1, false, 0, false, false, false},
    {0, 1, 1, false, 0, false, false, false},
    {0, 1, 1, false, 0, false, false, false},
    {0, 1, 1, false, 0, false, false, false}
};

// 5. 新增：按键映射表（扩展为4个按键，返回键映射为LV_KEY_ESC）
static const uint32_t key_map[] = {
    LV_KEY_UP,     // KEY_UP_GPIO
    LV_KEY_DOWN,   // KEY_DOWN_GPIO
    LV_KEY_ENTER,  // KEY_ENTER_GPIO
    LV_KEY_ESC     // KEY_BACK_GPIO（新增：返回键映射为ESC功能）
};

/**
 * @brief 初始化按键GPIO引脚（新增返回键配置）
 */
void key_gpio_init(void)
{
    // 扩展引脚掩码：包含新增的KEY_BACK_GPIO
    gpio_config_t io_conf = {
        .intr_type = GPIO_INTR_DISABLE,
        .mode = GPIO_MODE_INPUT,
        .pin_bit_mask = (1ULL << KEY_UP_GPIO) | 
                        (1ULL << KEY_DOWN_GPIO) | 
                        (1ULL << KEY_ENTER_GPIO) | 
                        (1ULL << KEY_BACK_GPIO),  // 新增返回键
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    gpio_config(&io_conf);
}

/**
 * @brief 读取按键状态并进行消抖处理（扩展长按相关初始化）
 */
static uint8_t key_debounce(gpio_num_t gpio_num, uint8_t key_index) {
    uint8_t current_state = gpio_get_level(gpio_num);
    uint32_t current_time = esp_timer_get_time() / 1000;
    if (current_state != key_states[key_index].last_state) {
        key_states[key_index].last_time = current_time;
        key_states[key_index].last_state = current_state;
    }
    if (current_time - key_states[key_index].last_time > KEY_DEBOUNCE_TIME) {
        if (key_states[key_index].stable_state == 1 && current_state == 0) {
            key_states[key_index].press_start_time = current_time;
            key_states[key_index].long_press_triggered = false;
            key_states[key_index].short_press_triggered = false;
            key_states[key_index].released_once = false;
        } else if (key_states[key_index].stable_state == 0 && current_state == 1) {
            key_states[key_index].pressed_handled = false;
        }
        key_states[key_index].stable_state = current_state;
    }
    return key_states[key_index].stable_state;
}

/**
 * @brief 读取按键状态并映射到LVGL按键值（新增返回键+确认键长按）
 */

//key.c 中替换原有 key_read 函数
void key_read(struct _lv_indev_drv_t* indev_drv, lv_indev_data_t* data) {
    static uint32_t last_key = 0;
    uint32_t act_key = 0;
    int pressed_key_idx = -1;
    uint32_t current_time = esp_timer_get_time() / 1000;

    // 1. 按键消抖检测（原有逻辑保留）
    for (int i = 0; i < 4; i++) {
        uint8_t state = key_debounce(
            (gpio_num_t[]){KEY_UP_GPIO, KEY_DOWN_GPIO, KEY_ENTER_GPIO, KEY_BACK_GPIO}[i], i
        );
        if (state == 0) {
            act_key = key_map[i];
            pressed_key_idx = i;
            break;
        }
    }

    // 2. 按页面类型+按键索引，分隔处理按键功能（核心重构）
    if (pressed_key_idx != -1) {
        // --------------------------
        // 2.1 确认键（索引2）：不同页面功能完全隔离
        // --------------------------
        if (pressed_key_idx == 2) {
            uint32_t press_duration = current_time - key_states[2].press_start_time;

            // ① 主页面（PAGE_TYPE_OTHER）：长按返回列表页
            if (g_current_page_type == PAGE_TYPE_OTHER) {
                if (press_duration >= LONG_PRESS_THRESHOLD && !key_states[2].long_press_triggered && !key_states[2].released_once) {
                    key_states[2].long_press_triggered = true;
                    key_states[2].short_press_triggered = true;
                    ESP_LOGI(TAG, "【主页面】确认键长按 → 返回列表页");
                    if (g_screen_msg_queue != NULL) {
                        screen_msg_t msg = SCREEN_MSG_TESTDEMO;
                        xQueueSend(g_screen_msg_queue, &msg, 0);
                        g_current_page_type = PAGE_TYPE_LIST;  // 同步更新页面状态
                    }
                    key_states[2].pressed_handled = true;
                    act_key = 0;
                }
            }
            // ② 列表页（PAGE_TYPE_LIST）：短按进入选中的spinbox页
            else if (g_current_page_type == PAGE_TYPE_LIST && !key_states[2].pressed_handled) {
                key_states[2].pressed_handled = true;
                ESP_LOGI(TAG, "【列表页】确认键短按 → 进入选中列表项");
                // 仅触发LVGL输入组的点击事件，无需额外操作（由list_item_event_cb处理）
            }
            // ③ spinbox页（PAGE_TYPE_SPINBOX）：短按切换光标/触发按钮点击
            else if (g_current_page_type == PAGE_TYPE_SPINBOX && !key_states[2].pressed_handled) {
                key_states[2].pressed_handled = true;
                if (current_spinbox_group != NULL && g_current_spinbox_idx != -1) {
                    lv_obj_t *focused = lv_group_get_focused(current_spinbox_group);
                    const spinbox_page_t *curr_page = &spinbox_pages[g_current_spinbox_idx];

                    if (focused == curr_page->spinbox) {
                        ESP_LOGI(TAG, "【spinbox页】确认键短按 → 切换光标位置");
                        // 光标切换逻辑（原有保留）
                        static uint8_t count = 0;
                        count++;
                        if (count == 6) {
                            count = 0;
                            lv_spinbox_set_cursor_pos(curr_page->spinbox, 0);
                            ESP_LOGI(TAG, "光标复位（%d）", count);
                            return;
                        }
                        uint32_t curr_pos = 0;
                        lv_obj_t *textarea = lv_obj_get_child(curr_page->spinbox, 0);
                        if (textarea != NULL) curr_pos = lv_textarea_get_cursor_pos(textarea);
                        else ESP_LOGE(TAG, "未找到spinbox内部textarea");

                        if (curr_pos > 6) curr_pos = 0;
                        uint32_t next_pos = (curr_pos + 1) % 7;  // 简化边界处理
                        lv_spinbox_set_cursor_pos(curr_page->spinbox, next_pos);
                        
                        esp_rom_delay_us(100);
                        uint32_t actual_pos = textarea ? lv_textarea_get_cursor_pos(textarea) : 0;
                        ESP_LOGI(TAG, "光标位置：%lu → %lu", curr_pos, actual_pos);
                    } else if (focused == curr_page->btn_exit || focused == curr_page->btn_confirm) {
                        ESP_LOGI(TAG, "【spinbox页】确认键短按 → 触发按钮点击");
                        trigger_button_click(focused, curr_page);
                    }
                }
            }
        }

        // --------------------------
        // 2.2 上下键（索引0/1）：不同页面功能隔离
        // --------------------------
        else if (pressed_key_idx == 0 || pressed_key_idx == 1) {
            if (key_states[pressed_key_idx].pressed_handled) return;  // 已处理则跳过

            // ① 列表页（PAGE_TYPE_LIST）：切换列表项焦点
            if (g_current_page_type == PAGE_TYPE_LIST && menu_group != NULL) {
                key_states[pressed_key_idx].pressed_handled = true;
                if (act_key == LV_KEY_UP) lv_group_focus_prev(menu_group);
                else lv_group_focus_next(menu_group);

                lv_obj_t *curr_focus = lv_group_get_focused(menu_group);
                if (curr_focus) {
                    lv_obj_t *label = lv_obj_get_child(curr_focus, 0);
                    if (label) ESP_LOGI(TAG, "【列表页】%s键 → 切换到：%s", 
                            (act_key == LV_KEY_UP) ? "上" : "下", lv_label_get_text(label));
                }
            }
            // ② spinbox页（PAGE_TYPE_SPINBOX）：调整数值
            else if (g_current_page_type == PAGE_TYPE_SPINBOX && g_current_spinbox_idx != -1) {
                key_states[pressed_key_idx].pressed_handled = true;
                const spinbox_page_t *curr_page = &spinbox_pages[g_current_spinbox_idx];
                if (curr_page->spinbox != NULL) {
                    if (act_key == LV_KEY_UP) {
                        //lv_spinbox_increment(curr_page->spinbox);  // 恢复数值递增逻辑
                        ESP_LOGI(TAG, "【spinbox页】上键 → 数值+1，当前：%ld", lv_spinbox_get_value(curr_page->spinbox));
                    } else {
                        //lv_spinbox_decrement(curr_page->spinbox);  // 恢复数值递减逻辑
                        ESP_LOGI(TAG, "【spinbox页】下键 → 数值-1，当前：%ld", lv_spinbox_get_value(curr_page->spinbox));
                    }
                }
            }
            // ③ 主页面（PAGE_TYPE_OTHER）：上下键无功能（可按需扩展）
            else if (g_current_page_type == PAGE_TYPE_OTHER) {
                key_states[pressed_key_idx].pressed_handled = true;
                ESP_LOGI(TAG, "【主页面】上下键 → 无功能");
            }
        }

        // --------------------------
        // 2.3 返回键（索引3）：不同页面功能隔离
        // --------------------------
        else if (pressed_key_idx == 3 && !key_states[3].pressed_handled) {
            key_states[3].pressed_handled = true;

            // ① 列表页（PAGE_TYPE_LIST）：返回主页面
            if (g_current_page_type == PAGE_TYPE_LIST) {
                ESP_LOGI(TAG, "【列表页】返回键 → 回到主页面");
                if (g_screen_msg_queue != NULL) {
                    screen_msg_t msg = SCREEN_MSG_UI_SCREEN1;
                    xQueueSend(g_screen_msg_queue, &msg, 0);
                    g_current_page_type = PAGE_TYPE_OTHER;  // 同步更新状态
                }
            }
            // ② spinbox页（PAGE_TYPE_SPINBOX）：切换焦点（spinbox↔按钮）
            else if (g_current_page_type == PAGE_TYPE_SPINBOX && current_spinbox_group != NULL) {
                lv_group_focus_next(current_spinbox_group);
                lv_obj_t *focused = lv_group_get_focused(current_spinbox_group);
                const spinbox_page_t *curr_page = &spinbox_pages[g_current_spinbox_idx];
                
                if (focused == curr_page->spinbox) ESP_LOGI(TAG, "【spinbox页】返回键 → 焦点切换到spinbox");
                else if (focused == curr_page->btn_exit) ESP_LOGI(TAG, "【spinbox页】返回键 → 焦点切换到退出按钮");
                else if (focused == curr_page->btn_confirm) ESP_LOGI(TAG, "【spinbox页】返回键 → 焦点切换到确认按钮");
            }
            // ③ 主页面（PAGE_TYPE_OTHER）：返回键无功能（可按需扩展）
            else if (g_current_page_type == PAGE_TYPE_OTHER) {
                ESP_LOGI(TAG, "【主页面】返回键 → 无功能");
            }
        }
    }

    // 3. 恢复按键松开处理（解决长按后短按误触发）
    else {
        if (key_states[2].stable_state == 1 && key_states[2].last_state == 0) {
            key_states[2].released_once = true;
            if (key_states[2].long_press_triggered) {
                ESP_LOGI(TAG, "确认键长按后松开 → 忽略短按");
                key_states[2].long_press_triggered = false;
                key_states[2].short_press_triggered = false;
            }
        }
    }

    // 4. 填充LVGL输入数据（原有逻辑保留）
    if (act_key != 0) {
        if (g_current_page_type != PAGE_TYPE_LIST && g_current_page_type != PAGE_TYPE_SPINBOX) {
            data->key = 0;
            data->state = LV_INDEV_STATE_REL;
            last_key = 0;
        } else {
            data->key = act_key;
            data->state = LV_INDEV_STATE_PR;
            last_key = act_key;
        }
    } else {
        data->key = 0;
        data->state = LV_INDEV_STATE_REL;
        last_key = 0;
    }
}
void key_reset_all_states(void) {
    for (int i = 0; i < 4; i++) {
        key_states[i].pressed_handled = false;
        key_states[i].long_press_triggered = false;
        key_states[i].short_press_triggered = false;
        key_states[i].stable_state = 1; // 未按下
        key_states[i].last_state = 1;   // 未按下
        key_states[i].press_start_time = 0; // 新增：重置长按起始时间
    }
}
