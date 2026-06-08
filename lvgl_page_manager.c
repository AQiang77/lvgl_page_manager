#include "ui.h"
#include "lv_timer.h"

static void lvgl_task_entry(void *parameter);

static void menu_app_ui_init(void);
static void switch_to_page(Page *page);
static void page_on_enter(Page *page);
static void page_on_leave(Page *page);
static void page_on_destroy(Page *page);

static void start_page_on_create(Page *page);

static lv_obj_t *create_info_card(lv_obj_t *parent, const char *title, const char *value, lv_coord_t x, lv_coord_t y);
static void gesture_event_cb(lv_event_t *e);

/*********anim***********/
static void anim_size_width_cb(void *var, int32_t v);
static void anim_size_height_cb(void *var, int32_t v);
static void anim_x_cb(void *var, int32_t v);
static void anim_y_cb(void *var, int32_t v);
static void delete_obj_timer_cb(lv_timer_t *timer);
static void anim_zoom(lv_obj_t *obj, uint32_t duration, uint32_t start_width, uint32_t end_width, uint32_t start_height, uint32_t end_height);
static void anim_height(lv_obj_t *obj, uint32_t duration, uint32_t start_height, uint32_t end_height);
static void anim_y(lv_obj_t *obj, uint32_t duration, uint32_t start_y, uint32_t end_y);
static void anim_x(lv_obj_t *obj, uint32_t duration, uint32_t start_x, uint32_t end_x);

/*********timer************/
static void timer_manager_callback(lv_timer_t *timer);

/**********object***********/
Page page_list[PAGE_SIZE] = {
    [PAGE_START] = {
        .id = PAGE_START,
        .app_id = -1,
        .name = "Start Page",
        .page_timer = NULL,
        .timer_interval = 0,
        .on_create = start_page_on_create,
        .on_enter = page_on_enter,
        .on_leave = page_on_leave,
        .on_destroy = page_on_destroy,
        .is_created = false,
    },
};

Page *current_page = NULL;
Page *last_page = NULL;
static rt_thread_t lvgl_task = RT_NULL;

static lv_style_t screen_style;

device_switch_t device_switch = {0};

#define UI_QUEUE_SIZE 10
rt_mailbox_t lvgl_mb = RT_NULL;
static rt_mutex_t lvgl_mutex = RT_NULL;
static rt_mutex_t page_mutex = RT_NULL;

rt_err_t ui_init(void)
{
    rt_err_t ret = RT_EOK;

    /* 初始化LVGL */
    ret = littlevgl2rtt_init("lcd");
    if (ret != RT_EOK)
    {
        return ret;
    }

    lvgl_mb = rt_mb_create("ui_mb", UI_QUEUE_SIZE, RT_IPC_FLAG_FIFO); // 创建一个消息队列
    if (lvgl_mb == RT_NULL)
    {
        return -RT_ERROR;
    }

    lvgl_mutex = rt_mutex_create("lvgl_mutex", RT_IPC_FLAG_FIFO);
    if (lvgl_mutex == RT_NULL)
    {
        log_e("Failed to create scroll mutex");
        return -RT_ERROR;
    }

    page_mutex = rt_mutex_create("page_mutex", RT_IPC_FLAG_FIFO);
    if (page_mutex == RT_NULL)
    {
        log_e("Failed to create scroll mutex");
        return -RT_ERROR;
    }

    lvgl_task = rt_thread_create("lvgl_task", lvgl_task_entry, RT_NULL, 8 * 1024, RT_THREAD_PRIORITY_HIGH, 10);
    if (lvgl_task != RT_NULL)
    {
        rt_thread_startup(lvgl_task);
    }
    menu_app_ui_init();
    return ret;
}

static void lvgl_task_entry(void *parameter)
{
    rt_uint32_t ms;
    while (1)
    {
        rt_mutex_take(lvgl_mutex, RT_WAITING_FOREVER);
        ms = lv_task_handler();
        rt_mutex_release(lvgl_mutex);
        rt_thread_mdelay(ms);
    }
}

/**********page init***********/
static void menu_app_ui_init(void)
{
    lv_style_init(&screen_style);
    lv_style_set_size(&screen_style, SCREEN_WIDTH, SCREEN_HEIGHT);
    lv_style_set_border_width(&screen_style, 0);
    lv_style_set_pad_all(&screen_style, 0);
    lv_style_set_opa(&screen_style, LV_OPA_COVER);
    lv_style_set_bg_color(&screen_style, lv_color_hex(LV_COLOR_THEME_BLACK));
    lv_style_set_text_color(&screen_style, lv_color_hex(LV_COLOR_THEME_WIHTE));

    current_page = &page_list[PAGE_START];
    last_page = &page_list[PAGE_START];

    lv_timer_t *timer = lv_timer_create(timer_manager_callback, 10, NULL);
    page_on_enter(&page_list[PAGE_START]);
}

static void timer_manager_callback(lv_timer_t *timer)
{
    static uint32_t last_tick = 0;
    uint32_t current_tick = rt_tick_get();
    uint32_t elapsed_ms = (current_tick - last_tick) * (1000 / RT_TICK_PER_SECOND);

    if (elapsed_ms < 10)
        return; // 最小间隔10ms

    rt_mutex_take(page_mutex, RT_WAITING_FOREVER);
    Page *page = current_page;

    if (current_page == NULL)
    {
        rt_mutex_release(page_mutex);
        last_tick = current_tick;
        return;
    }

    if (page->page_timer && page->timer_interval > 0 && page->is_created)
    {
        page->timer_counter += elapsed_ms;
        if (page->timer_counter >= page->timer_interval)
        {
            page->timer_counter = 0;
            if (current_page && current_page->id == page->id)
            {
                page->page_timer(timer);
            }
        }
    }
    last_tick = current_tick;
    rt_mutex_release(page_mutex);
}

static void start_page_on_create(Page *page)
{
    log_d("start_page_on_create\n");
}

/**********page manger***********/
static void page_on_enter(Page *page)
{
    log_d("page_on_enter: %d\n", page->id);
    if (!page)
        return;

    if (page->is_created == false)
    {
        page->root = lv_obj_create(NULL);
        lv_obj_add_style(page->root, &screen_style, 0);
        lv_obj_add_event_cb(page->root, gesture_event_cb, LV_EVENT_GESTURE, (void *)(uintptr_t)page->id);
        page->group = lv_group_create();
        lv_group_set_wrap(page->group, false);
        if (page->group_cb != NULL)
        {
            lv_group_set_focus_cb(page->group, page->group_cb);
        }

        page->on_create(page);
        page->is_created = true;
        page->timer_counter = 0;
    }

    if (page->id == PAGE_START)
    {
        lv_scr_load(page->root);
    }
    else
    {
        lv_scr_load_anim(page->root, LV_SCR_LOAD_ANIM_FADE_ON, 300, 0, false);
    }
}

static void page_on_leave(Page *page)
{
    if (!page)
        return;
    log_d("page_on_leave: %d\n", page->id);
    if (page->id < PAGE_SIZE)
    {
        if (page->root)
        {
            lv_obj_clean(page->root); // 清空页面内容
        }
        if (page->group)
        {
            lv_group_remove_all_objs(page->group);
        }
    }

    page->timer_counter = 0;
}

static void page_on_destroy(Page *page)
{
    if (page->root)
    {
        lv_obj_del(page->root); // 销毁LVGL容器
        page->root = NULL;
        page->is_created = false;
    }

    if (page->timer)
    {
        lv_timer_del(page->timer); // 停止定时器
        page->timer = NULL;
    }

    if (page->group)
    {
        lv_group_del(page->group);
        page->group = NULL;
    }
}

static void switch_to_page(Page *page)
{
    if (page->id < 0 || page->id >= PAGE_SIZE)
        return;

    rt_mutex_take(page_mutex, RT_WAITING_FOREVER);
    last_page = current_page;
    current_page = page;
    log_d("switch_to_page: %d->%d\n", last_page->id, current_page->id);

    if (last_page->on_leave)
    {
        last_page->on_leave(last_page);
    }

    if (current_page->on_enter)
    {
        current_page->on_enter(current_page);
    }

    rt_mutex_release(page_mutex);
}

static lv_obj_t *create_info_card(lv_obj_t *parent, const char *title, const char *value, lv_coord_t x, lv_coord_t y)
{
    // 创建卡片容器
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_set_size(card, 160, 60);
    lv_obj_set_pos(card, x, y);
    lv_obj_set_style_bg_color(card, lv_color_hex(LV_COLOR_THEME_DIM_GRAY), 0);
    lv_obj_set_style_radius(card, 10, 0);
    lv_obj_set_style_border_width(card, 0, 0);
    lv_obj_set_style_pad_all(card, 0, 0);
    lv_obj_set_scrollbar_mode(card, LV_SCROLLBAR_MODE_OFF);

    // 创建标题标签
    lv_obj_t *title_label = lv_label_create(card);
    lv_obj_align(title_label, LV_ALIGN_TOP_MID, 0, 5);
    lv_label_set_text(title_label, title);
    lv_obj_set_style_text_font(title_label, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(title_label, lv_color_hex(LV_COLOR_THEME_GRAY), 0);

    // 创建值标签
    lv_obj_t *value_label = lv_label_create(card);
    lv_obj_align(value_label, LV_ALIGN_BOTTOM_MID, 0, -10);
    lv_label_set_text(value_label, value);
    lv_obj_set_style_text_font(value_label, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(value_label, lv_color_hex(LV_COLOR_THEME_WIHTE), 0);

    return card;
}

/*********anim***********/
static void anim_size_width_cb(void *var, int32_t v)
{
    lv_obj_set_width(var, v);
}

static void anim_size_height_cb(void *var, int32_t v)
{
    lv_obj_set_height(var, v);
}

static void anim_x_cb(void *var, int32_t v)
{
    lv_obj_set_x(var, v);
}

static void anim_y_cb(void *var, int32_t v)
{
    lv_obj_set_y(var, v);
}

static void delete_obj_timer_cb(lv_timer_t *timer)
{
    Page *page = (Page *)lv_timer_get_user_data(timer);
    page_on_destroy(page);
}

static void anim_zoom(lv_obj_t *obj, uint32_t duration, uint32_t start_width, uint32_t end_width, uint32_t start_height, uint32_t end_height)
{
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, obj);
    lv_anim_set_values(&a, start_width, end_width);
    lv_anim_set_exec_cb(&a, anim_size_width_cb);
    lv_anim_set_duration(&a, duration);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_start(&a);

    lv_anim_init(&a);
    lv_anim_set_var(&a, obj);
    lv_anim_set_values(&a, start_height, end_height);
    lv_anim_set_exec_cb(&a, anim_size_height_cb);
    lv_anim_set_duration(&a, duration);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_start(&a);
}

static void anim_height(lv_obj_t *obj, uint32_t duration, uint32_t start_height, uint32_t end_height)
{
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, obj);
    lv_anim_set_values(&a, start_height, end_height);
    lv_anim_set_duration(&a, duration);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_set_exec_cb(&a, anim_size_height_cb);
    lv_anim_start(&a);
}

static void anim_y(lv_obj_t *obj, uint32_t duration, uint32_t start_y, uint32_t end_y)
{
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, obj);
    lv_anim_set_values(&a, start_y, end_y);
    lv_anim_set_exec_cb(&a, anim_y_cb);
    lv_anim_set_duration(&a, duration);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_start(&a);
}

static void anim_x(lv_obj_t *obj, uint32_t duration, uint32_t start_x, uint32_t end_x)
{
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, obj);
    lv_anim_set_values(&a, start_x, end_x);
    lv_anim_set_exec_cb(&a, anim_x_cb);
    lv_anim_set_duration(&a, duration);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_start(&a);
}

device_switch_t *get_device_switch(void)
{
    return &device_switch;
}
