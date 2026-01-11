#include "screen_switch.h"
#include "demo.h"  // 包含testdemo()函数声明
#include "esp_log.h"
#include "key.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "esp_log.h"
#include "demo.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
//计算映射表长度列表长度
#define ITEM_SCREEN_MAP_LEN    (sizeof(screen_map) / sizeof(screen_map[0]))
#define TAG "SCREEN_SWITCH"
extern lv_group_t *menu_group;
// 全局消息队列句柄（定义）
QueueHandle_t g_screen_msg_queue = NULL;
extern lv_obj_t *list;

const screen_map_t screen_map[5] = {
    {
        .item_name = "电池总容量",
        .init_screen = ui_settVtotal_screen_init,
        .destroy_screen = ui_settVtotal_screen_destroy,
        .screen_obj = &ui_settVtotal
    },
    {
        .item_name = "充满电压",  // 替换为你的列表项名称
        .init_screen = ui_setfullV_screen_init,  // 替换为实际初始化函数
        .destroy_screen = ui_setfullV_screen_destroy,  // 替换为实际销毁函数
        .screen_obj = &ui_setfullV  // 替换为实际页面对象指针
    },
    {
        .item_name = "放空电压",
        .init_screen = ui_setfkV_screen_init,
        .destroy_screen = ui_setfkV_screen_destroy,
        .screen_obj = &ui_setfkV
    },
    {
        .item_name = "剩余容量",
        .init_screen = ui_leastV_screen_init,
        .destroy_screen = ui_leastV_screen_destroy,
        .screen_obj = &ui_leastV
    },
    {
        .item_name = "低容量报警",
        .init_screen = ui_setlowVwarn_screen_init,
        .destroy_screen = ui_setlowVwarn_screen_destroy,
        .screen_obj = &ui_setlowVwarn
    }
};
/**
 * 内部函数：验证LVGL对象是否有效（强化检查）
 */
static bool obj_is_valid_safe(lv_obj_t *obj) {
    // 1. 指针非空检查
    if (obj == NULL) {
        ESP_LOGE(TAG, "对象指针为空");
        return false;
    }
    // 2. LVGL对象有效性检查（调用LVGL原生接口）
    if (!lv_obj_is_valid(obj)) {
        ESP_LOGE(TAG, "LVGL对象无效（已被销毁或未初始化）");
        return false;
    }
    // 3. 屏幕对象特殊检查：父对象必须为NULL
    if (lv_obj_get_parent(obj) != NULL) {
        ESP_LOGW(TAG, "屏幕对象父对象异常，已自动修复");
        lv_obj_set_parent(obj, NULL); // 修复父对象
    }
    return true;
}

/**
 * 切换到ui_Screen1（核心实现）
 */
void screen_switch_to_ui_Screen1(void) {
    key_reset_all_states();
    // 第一层防护：LVGL核心是否初始化
    if (!lv_is_initialized()) {
        ESP_LOGE(TAG, "切换失败：LVGL核心未初始化");
        return;
    }

    // 第二层防护：ui_Screen1有效性检查，无效则重新初始化
    if (!obj_is_valid_safe(ui_home)) {
        ESP_LOGW(TAG, "ui_home无效，开始重新初始化");
        // 先销毁无效对象，避免内存泄漏
        if (ui_home != NULL) {
            ui_home_screen_destroy();
            ui_home = NULL;
        }
        // 调用UI工具生成的完整初始化函数（包含主题、控件配置）
        g_current_page_type = PAGE_TYPE_OTHER;
        ui_home_screen_init();
        lv_disp_load_scr(ui_home);
        ESP_LOGI("SCREEN", "切换到ui_home，页面状态更新为PAGE_TYPE_OTHER");
        // 重新检查，仍无效则终止
        if (!obj_is_valid_safe(ui_home)) {
            ESP_LOGE(TAG, "ui_home重新初始化失败，切换终止");
            return;
        }
    }

    // 第三层防护：避免重复切换（当前已是目标页面则不操作）
    if (screen_is_current(ui_home)) {
        ESP_LOGD(TAG, "当前已在ui_home页面，无需切换");
        return;
    }

    // 安全切换屏幕
    //
    ESP_LOGI(TAG, "成功切换到ui_home（指针：%p）", ui_home);
}

/**
 * 切换到testdemo（核心实现）
 */
void screen_switch_to_testdemo(void) {
    // 第一层防护：LVGL核心是否初始化
    // 切换到 testdemo 后
    key_reset_all_states();
    if (!lv_is_initialized()) {
        ESP_LOGE(TAG, "切换失败：LVGL核心未初始化");
        return;
    }

    // 第二层防护：获取testdemo页面并验证有效性
    lv_obj_t *scr_testdemo = testdemo();
    if (!obj_is_valid_safe(scr_testdemo)) {
        ESP_LOGW(TAG, "testdemo无效，开始重新创建");
        // 销毁无效对象
        testdemo_screen_destroy();
        // 重新创建页面
        scr_testdemo = testdemo();
        // 重新检查，仍无效则终止
        if (!obj_is_valid_safe(scr_testdemo)) {
            ESP_LOGE(TAG, "testdemo重新创建失败，切换终止");
            return;
        }
    }

    // 第三层防护：避免重复切换
    if (screen_is_current(scr_testdemo)) {
        ESP_LOGD(TAG, "当前已在testdemo页面，无需切换");
        return;
    }

    // 安全切换屏幕
    lv_disp_load_scr(scr_testdemo);
    ESP_LOGI(TAG, "成功切换到testdemo（指针：%p）", scr_testdemo);
        if (menu_group != NULL) {
        lv_group_set_focus_cb(menu_group, NULL);  // 临时禁用焦点回调，避免触发点击
        lv_group_set_focus_cb(menu_group, NULL);  // 若有自定义回调，可恢复为你的回调函数
    }
    g_current_page_type = PAGE_TYPE_LIST;
    g_current_spinbox_idx = -1;  // 重置spinbox索引
    vTaskDelay(pdMS_TO_TICKS(20));
    //key_reset_all_states();      // 重置按键状态
    // 3. 切换输入组：绑定回列表页的menu_group
    lv_indev_t *key_indev = lv_indev_get_next(NULL);
    if (key_indev == NULL) {
        ESP_LOGE(TAG, "获取按键输入设备失败！");
    } else if (menu_group == NULL) {
        ESP_LOGE(TAG, "menu_group未初始化！");
    } else {
        lv_indev_set_group(key_indev, menu_group);
        ESP_LOGI(TAG, "按键输入设备已绑定到menu_group");
    }
    if (list != NULL) {  // 确保列表对象已创建
        // 遍历所有列表项，清除状态
        uint32_t child_count = lv_obj_get_child_cnt(list);
        for (uint32_t i = 0; i < child_count; i++) {
            lv_obj_t *item = lv_obj_get_child(list, i);
            if (item != NULL) {
                // 清除所有状态（包括焦点、选中、按下等）
                lv_obj_clear_state(item, LV_STATE_ANY);
                ESP_LOGD("LIST", "已清除列表项%lu的所有状态", i);
            }
        }
    }
            // 7. 强制设置初始焦点并刷新样式
    lv_obj_t *first_item = lv_obj_get_child(list, 0);
    if (first_item != NULL && menu_group != NULL) {
        lv_group_focus_obj(first_item);
        // 强制刷新焦点样式（确保视觉可见）
        lv_obj_refresh_style(first_item, LV_PART_MAIN, LV_STYLE_PROP_ALL);
        ESP_LOGI("LIST", "焦点已设置到第一个列表项，样式已刷新");
    }

}

/**
 * 判断当前是否为目标页面
 */
bool screen_is_current(lv_obj_t *target_screen) {
    if (!obj_is_valid_safe(target_screen)) {
        return false;
    }
    lv_obj_t *curr_scr = lv_scr_act(); // 获取当前活动屏幕
    return (curr_scr == target_screen);
}

/**
 * 初始化消息队列
 */
bool screen_switch_queue_init(void) {
    // 创建消息队列（容量10，存储screen_msg_t类型）
    g_screen_msg_queue = xQueueCreate(10, sizeof(screen_msg_t));
    if (g_screen_msg_queue == NULL) {
        ESP_LOGE(TAG, "消息队列创建失败");
        return false;
    }
    ESP_LOGI(TAG, "消息队列初始化成功");
    return true;
}
void item_switch_screen(const char *item_text) {
    if (item_text == NULL) {
        ESP_LOGE("DEMO", "切换失败：页面名称为空");
        return;
    }

    // 1. 查找当前页面在spinbox_pages中的索引
    int target_idx = -1;
    for (int i = 0; i < 6; i++) {
        if (strcmp(item_text, spinbox_pages[i].page_name) == 0) {
            target_idx = i;
            break;
        }
    }
    if (target_idx == -1) {
        ESP_LOGE("DEMO", "切换失败：未找到页面「%s」", item_text);
        return;
    }
    g_current_spinbox_idx = target_idx;  // 更新当前spinbox索引
    const spinbox_page_t *target_page = &spinbox_pages[target_idx];

    //2. 销毁当前显示的页面（若为spinbox页）
    if (g_current_page_type == PAGE_TYPE_SPINBOX && g_current_spinbox_idx != -1) {
        const spinbox_page_t *prev_page = &spinbox_pages[g_current_spinbox_idx];
        if (prev_page->spinbox != NULL) {
            // 调用对应页面的销毁函数（需确保每个页面有销毁函数）
            switch (g_current_spinbox_idx) {
                case 1: ui_settVtotal_screen_destroy(); break;
                case 2: ui_setfullV_screen_destroy(); break;
                case 3: ui_setfkV_screen_destroy(); break;
                case 4: ui_leastV_screen_destroy(); break;
                case 5: ui_setlowVwarn_screen_destroy(); break;
            }
        }
    }

    // 3. 加载目标spinbox页面
    lv_obj_t *target_scr = NULL;
    // 根据索引获取目标页面对象（需确保item_screen_map与spinbox_pages索引对应）
    // 若没有item_screen_map，直接根据页面初始化函数获取（示例）
    switch (target_idx) {
        case 1: target_scr = ui_settVtotal; break;
        case 2: target_scr = ui_setfullV; break;
        case 3: target_scr = ui_setfkV; break;
        case 4: target_scr = ui_leastV; break;
        case 5: target_scr = ui_setlowVwarn; break;
    }
    if (target_scr == NULL) {
        ESP_LOGE("DEMO", "切换失败：页面「%s」对象为空", item_text);
        return;
    }
    lv_disp_load_scr(target_scr);

    // 4. 同步页面状态与输入组
    g_current_page_type = PAGE_TYPE_SPINBOX;  // 标记为spinbox页
    init_spinbox_group((spinbox_page_t *)target_page);  // 初始化spinbox输入组
    key_reset_all_states();  // 重置按键状态，避免残留

    ESP_LOGI("DEMO", "成功切换到spinbox页：%s（索引：%d）", item_text, target_idx);
}