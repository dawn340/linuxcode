idf_component_register(
    # 1. 列出所有需要编译的 .c 文件（含 guiguider 子目录的文件）
    SRCS "ina2199.c" "ble_app.c"
         "main.c"
         "lv_port.c"
         "nvs.c"
         "demo.c"
         "lvgl_demo/screens/ui_home.c"
         "lvgl_demo/ui.c"
         "lvgl_demo/ui_helpers.c"  
         "lvgl_demo/fonts/ui_font_Fontregular14.c"
         "key.c"    # 2. 声明头文件搜索路径（确保能找到 .h 文件）
         "screen_switch.c"
         "lvgl_demo/screens/ui_settVtotal.c"
         "lvgl_demo/screens/ui_setfullV.c"
         "lvgl_demo/screens/ui_setfkV.c"
         "lvgl_demo/screens/ui_leastV.c"
         "lvgl_demo/screens/ui_setlowVwarn.c"

    INCLUDE_DIRS "."
    PRIV_REQUIRES nvs_flash bt driver lvgl bsp wexcube)