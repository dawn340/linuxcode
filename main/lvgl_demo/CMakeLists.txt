SET(SOURCES screens/ui_home.c
    screens/ui_settVtotal.c
    screens/ui_setfullV.c
    screens/ui_setfkV.c
    screens/ui_leastV.c
    screens/ui_setlowVwarn.c
    ui.c
    components/ui_comp_hook.c
    ui_helpers.c
    fonts/ui_font_Fontregular14.c)

add_library(ui ${SOURCES})
