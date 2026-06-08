#ifndef __UI_H__
#define __UI_H__

#ifdef __cplusplus__
extern "C"
{
#endif

#include "lvgl.h"
#include "rtthread.h" //User your rtos here.

#define SCREEN_WIDTH 480
#define SCREEN_HEIGHT 480

    enum
    {
        PAGE_START = 0,
        PAGE_HOME,
        PAGE_SIZE,
    };
    typedef uint8_t PageType;

    enum
    {
        APP_1 = 0,
        APP_SIZE,
    };
    typedef uint8_t AppType;

    typedef enum
    {
        GESTURE_NONE = 0,
        GESTURE_LEFT = (1 << 0),
        GESTURE_RIGHT = (1 << 1),
        GESTURE_UP = (1 << 2),
        GESTURE_DOWN = (1 << 3),
    } GestureDirection;

    typedef struct Page
    {
        lv_obj_t *root;                        // 页面根容器
        lv_obj_t *last_root;                  // 上一个页面根容器
        lv_group_t *group;                     // scroll_group指针
        lv_obj_t *last_group_obj;              // 上一个group对象
        lv_timer_t *timer;                     // 页面定时器
        const char *name;                      // 页面名称
        void (*group_cb)(lv_group_t *group);   // 焦点回调
        void (*page_timer)(lv_timer_t *timer); // 页面定时器回调
        void (*on_create)(struct Page *);      // 初始化回调
        void (*on_destroy)(struct Page *);     // 销毁回调
        void (*on_enter)(struct Page *);       // 页面进入事件
        void (*on_leave)(struct Page *);       // 页面离开事件
        bool is_created;
        PageType id;             // 页面ID
        AppType app_id;          // 应用ID
        uint16_t timer_interval; // 页面定时器间隔
        uint32_t timer_counter;  // 计数器
    } Page;

    typedef struct app_info
    {
        const lv_image_dsc_t *icon_dsc;
        const char *name;
        const char *text_title[8];
        const char *text_data[8];
        uint8_t text_count;
        uint8_t id;
    } app_info;

    enum
    {
        UI_EVENT_NONE = 0,
    };
    typedef uint8_t ui_event_type_t;

    enum
    {
        UI_EVENT_KEY = 0,
    };
    typedef uint8_t ui_update_type_t; // ✅ 优化：使用 uint8_t

    enum
    {
        INIT_X_ERROR = 0,
    };
    typedef uint16_t init_error_t;

    rt_err_t ui_init(void);

/*UI color */
#define LV_COLOR_THEME_BLACK 0x000000
#define LV_COLOR_THEME_WIHTE 0xffffff
#define LV_COLOR_THEME_GREEN 0x00ff00
#define LV_COLOR_THEME_YELLOW 0xff9d00
#define LV_COLOR_WARM_RED 0xff0027
#define LV_COLOR_BTN_BLUE 0x2195f6
#define LV_COLOR_THEME_GRAY 0xa1a1a1
#define LV_COLOR_THEME_DIM_GRAY 0x3a3a3a

/*
    LV_FONT_DECLARE(your_font);
    LV_IMG_DECLARE(you_picture);
*/
    typedef struct device_switch
    {
        bool wifi_enable;
    } device_switch_t;

    device_switch_t *get_device_switch(void);

#ifdef __cplusplus__
}
#endif

#endif /* __UI_H__ */