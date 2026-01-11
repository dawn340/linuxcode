idf_component_register(
    SRCS "wexcube.c" 
    INCLUDE_DIRS "." 
    REQUIRES log bt nvs_flash esp_event  # 确保依赖 NVS 组件
)
INCLUDE_DIRECTORIES("../../main")