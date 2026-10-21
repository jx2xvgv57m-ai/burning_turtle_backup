/**
 * @file monitor_ui.c
 * @brief 监测器界面：桌面(S1 线稿 + 信息栏) + 底部选择栏 + 设备在线监测页(摇杆翻页) + 队徽水印。
 *
 * 交互（五向摇杆 / LVGL keypad）：
 *   - 上/下：设备监测页翻页；
 *   - 左 或 中键：从监测页返回桌面；中键进入“设备监测”。
 * 队徽：96x96 老图在运行时放大 ~1.7x 铺在所有屏最顶层，透明度 MONITOR_LOGO_OPA。
 * S1 线稿：A8 蒙版（monitor_s1.h），按使能状态运行时染色：绿=使能 / 红=失能 / 黄=auto。
 */
#include "monitor_ui.h"
#include "monitor.h"
#include "lvgl.h"
#include "lv_port_indev.h"
#include "monitor_logo.h"
#include "monitor_s1.h"
#include <string.h>

extern const lv_font_t monitor_font_cn;

/* —— 主题 —— */
#define MONITOR_BG_COLOR      0x10131AUL
#define MONITOR_PANEL_COLOR   0x1A2029UL
#define MONITOR_ACCENT_COLOR  0xF0771DUL
#define MONITOR_TEXT_COLOR    0xE7EAEFUL
#define MONITOR_TEXT_DIM      0x8A93A3UL
#define MONITOR_ONLINE_COLOR  0x2ECC71UL   /* 在线 / 使能 */
#define MONITOR_OFFLINE_COLOR 0xE74C3CUL   /* 离线 / 失能 */
#define MONITOR_AUTO_COLOR    0xF1C40FUL   /* auto（占位，黄） */
#define MONITOR_LOGO_OPA      40U          /* 水印 ~16%，淡化 */

/* —— 屏幕 —— */
static lv_obj_t *s_home_screen = NULL;
static lv_obj_t *s_dev_screen  = NULL;

/* —— 桌面控件 —— */
static lv_obj_t *s_home_s1_img       = NULL;   /* S1 线稿（按状态染色） */
static lv_obj_t *s_home_enable_label = NULL;   /* 使能/失能/auto */
static lv_obj_t *s_home_menu_btn     = NULL;

/* —— 信息栏日志 —— */
#define LOG_TEXT_MAX 192U                    /* 日志文本缓冲（UTF-8 字节），满则丢最旧 */
static lv_obj_t  *s_log_body  = NULL;        /* 可滚动正文容器 */
static lv_obj_t  *s_log_label = NULL;        /* 多行日志标签（最新在底部） */
static char       s_log_text[LOG_TEXT_MAX];
static uint16_t   s_log_len = 0U;            /* 当前已用字节 */

/* —— 监测页控件 —— */
#define DEV_PAGE_SIZE 4                          /* 每页设备数（4 行恰好填满一屏） */
static lv_obj_t *s_dev_back_btn   = NULL;
static lv_obj_t *s_dev_row[MODULE_COUNT];        /* 行容器，翻页显隐 */
static lv_obj_t *s_dev_name[MODULE_COUNT];       /* 每行设备名（可随排序重赋） */
static lv_obj_t *s_dev_dot[MODULE_COUNT];
static lv_obj_t *s_dev_status[MODULE_COUNT];
static uint32_t  s_dev_order[MODULE_COUNT];      /* 显示位 -> 设备下标（离线在前） */
static lv_obj_t *s_dev_page_label = NULL;        /* “1/2” */
static uint32_t  s_dev_page       = 0U;
static uint32_t  s_dev_page_count = 1U;

/* —— 变化检测缓存 —— */
static uint8_t s_last_online[MODULE_COUNT];
static Monitor_EnableState s_last_enable = 0;
static uint8_t s_cache_valid = 0U;

static const char *const s_txt_enabled  = "使能";
static const char *const s_txt_disabled = "失能";
static const char *const s_txt_auto     = "auto";
static const char *const s_txt_online   = "在线";
static const char *const s_txt_offline  = "离线";

static void ui_open_device(void);
static void ui_back_home(void);
static void ui_dev_page_set(uint32_t page);

static uint32_t ui_enable_color(Monitor_EnableState en)
{
    if (en == MONITOR_ENABLE_ENABLED) return MONITOR_ONLINE_COLOR;
    if (en == MONITOR_ENABLE_AUTO)    return MONITOR_AUTO_COLOR;
    return MONITOR_OFFLINE_COLOR;
}

static const char *ui_enable_text(Monitor_EnableState en)
{
    if (en == MONITOR_ENABLE_ENABLED) return s_txt_enabled;
    if (en == MONITOR_ENABLE_AUTO)    return s_txt_auto;
    return s_txt_disabled;
}

/* —————————————————————— 基础控件 —————————————————————— */
static void ui_make_transparent(lv_obj_t *obj)
{
    lv_obj_clear_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(obj, 0, 0);
    lv_obj_set_style_pad_all(obj, 0, 0);
}

static lv_obj_t *ui_add_dot(lv_obj_t *parent, uint32_t color)
{
    lv_obj_t *dot = lv_obj_create(parent);
    lv_obj_set_size(dot, 12, 12);
    lv_obj_set_style_bg_color(dot, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(dot, 0, 0);
    lv_obj_clear_flag(dot, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return dot;
}

static lv_obj_t *ui_add_title(lv_obj_t *scr, const char *text)
{
    lv_obj_t *label = lv_label_create(scr);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, &monitor_font_cn, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(MONITOR_TEXT_COLOR), 0);
    lv_obj_align(label, LV_ALIGN_TOP_LEFT, 12, 10);
    return label;
}

static lv_obj_t *ui_add_menu_button(lv_obj_t *parent, const char *text)
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_set_style_bg_color(btn, lv_color_hex(MONITOR_PANEL_COLOR), 0);
    lv_obj_set_style_bg_color(btn, lv_color_hex(MONITOR_ACCENT_COLOR), LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(btn, 8, 0);
    lv_obj_set_style_pad_hor(btn, 16, 0);
    lv_obj_set_height(btn, 34);
    lv_obj_clear_flag(btn, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *label = lv_label_create(btn);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, &monitor_font_cn, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(MONITOR_TEXT_COLOR), 0);
    lv_obj_center(label);

    return btn;
}

/* 队徽水印：放大、淡色、浮到最顶层（在所有控件之后调用才在最上面） */
static void ui_add_logo_background(lv_obj_t *scr)
{
    lv_obj_t *img = lv_image_create(scr);
    lv_image_set_src(img, &monitor_logo_img);
    lv_image_set_scale(img, 435);                 /* 96 * 435/256 ≈ 163px */
    lv_obj_align(img, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_image_opa(img, MONITOR_LOGO_OPA, 0);
    lv_obj_clear_flag(img, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_move_foreground(img);                  /* 水印盖在最上面 */
}

static void ui_style_screen(lv_obj_t *scr)
{
    lv_obj_set_style_bg_color(scr, lv_color_hex(MONITOR_BG_COLOR), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    lv_obj_clear_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
}

/* —————————————————————— 导航 —————————————————————— */
static void ui_group_focus(lv_obj_t *obj)
{
    lv_group_t *g = lv_port_indev_get_group();
    lv_group_remove_all_objs(g);
    lv_group_add_obj(g, obj);
    lv_group_focus_obj(obj);
}

static void ui_open_device(void)
{
    ui_group_focus(s_dev_back_btn);
    lv_screen_load(s_dev_screen);
}

static void ui_back_home(void)
{
    ui_group_focus(s_home_menu_btn);
    lv_screen_load(s_home_screen);
}

/* —————————————————————— 事件回调 —————————————————————— */
static void home_menu_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_CLICKED) ui_open_device();
}

static void dev_back_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_CLICKED)
    {
        ui_back_home();
    }
    else if (code == LV_EVENT_KEY)
    {
        uint32_t key = lv_event_get_key(e);
        if (key == LV_KEY_LEFT)
        {
            ui_back_home();
        }
        else if (key == LV_KEY_UP && s_dev_page > 0U)
        {
            ui_dev_page_set(s_dev_page - 1U);
        }
        else if (key == LV_KEY_DOWN && (s_dev_page + 1U) < s_dev_page_count)
        {
            ui_dev_page_set(s_dev_page + 1U);
        }
    }
}

/* —————————————————————— 翻页 —————————————————————— */
static void ui_dev_page_set(uint32_t page)
{
    if (page >= s_dev_page_count) page = s_dev_page_count - 1U;
    s_dev_page = page;

    for (uint32_t i = 0U; i < module_count; ++i)
    {
        if (s_dev_row[i] == NULL) continue;
        if ((i / DEV_PAGE_SIZE) == page)
            lv_obj_clear_flag(s_dev_row[i], LV_OBJ_FLAG_HIDDEN);
        else
            lv_obj_add_flag(s_dev_row[i], LV_OBJ_FLAG_HIDDEN);
    }

    if (s_dev_page_label != NULL)
        lv_label_set_text_fmt(s_dev_page_label, "%u/%u",
                              (unsigned)(s_dev_page + 1U), (unsigned)s_dev_page_count);
}

/* —————————————————————— 屏幕构建 —————————————————————— */
static void ui_build_home(void)
{
    s_home_screen = lv_screen_active();
    ui_style_screen(s_home_screen);
    ui_add_title(s_home_screen, "车辆状态");

    /* S1 线稿：左上角，按使能状态染色（绿/红/黄） */
    s_home_s1_img = lv_image_create(s_home_screen);
    lv_image_set_src(s_home_s1_img, &monitor_s1_img);
    lv_obj_align(s_home_s1_img, LV_ALIGN_TOP_LEFT, 12, 36);
    lv_obj_set_style_image_recolor_opa(s_home_s1_img, LV_OPA_COVER, 0);
    lv_obj_set_style_image_recolor(s_home_s1_img, lv_color_hex(MONITOR_OFFLINE_COLOR), 0);
    lv_obj_clear_flag(s_home_s1_img, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);

    /* 状态文字：使能/失能/auto，位于 S1 下方并同色 */
    s_home_enable_label = lv_label_create(s_home_screen);
    lv_label_set_text(s_home_enable_label, ui_enable_text(MONITOR_ENABLE_DISABLED));
    lv_obj_set_style_text_font(s_home_enable_label, &monitor_font_cn, 0);
    lv_obj_set_style_text_color(s_home_enable_label, lv_color_hex(MONITOR_OFFLINE_COLOR), 0);
    lv_obj_align_to(s_home_enable_label, s_home_s1_img, LV_ALIGN_OUT_BOTTOM_MID, 0, 6);

    /* 右侧信息栏（日志占位，先留空） */
    lv_obj_t *info = lv_obj_create(s_home_screen);
    lv_obj_clear_flag(info, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(info, lv_color_hex(MONITOR_PANEL_COLOR), 0);
    lv_obj_set_style_bg_opa(info, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(info, 10, 0);
    lv_obj_set_style_border_width(info, 0, 0);
    lv_obj_set_style_pad_all(info, 10, 0);
    lv_obj_set_size(info, 118, 148);
    lv_obj_align(info, LV_ALIGN_TOP_RIGHT, -12, 36);
    lv_obj_set_layout(info, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(info, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(info, 6, 0);

    lv_obj_t *info_title = lv_label_create(info);
    lv_label_set_text(info_title, "信息");
    lv_obj_set_style_text_font(info_title, &monitor_font_cn, 0);
    lv_obj_set_style_text_color(info_title, lv_color_hex(MONITOR_TEXT_DIM), 0);

    /* 正文区：可滚动日志标签，最新在底部（MonitorUi_AddLog 追加） */
    s_log_body = lv_obj_create(info);
    lv_obj_clear_flag(s_log_body, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(s_log_body, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_log_body, 0, 0);
    lv_obj_set_style_pad_all(s_log_body, 0, 0);
    lv_obj_set_width(s_log_body, LV_PCT(100));
    lv_obj_set_flex_grow(s_log_body, 1);     /* 占满标题下方剩余高度 */
    lv_obj_add_flag(s_log_body, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(s_log_body, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(s_log_body, LV_SCROLLBAR_MODE_OFF);

    s_log_label = lv_label_create(s_log_body);
    lv_label_set_long_mode(s_log_label, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(s_log_label, LV_PCT(100));
    lv_obj_set_style_text_font(s_log_label, &monitor_font_cn, 0);
    lv_obj_set_style_text_color(s_log_label, lv_color_hex(MONITOR_TEXT_COLOR), 0);
    lv_label_set_text(s_log_label, "");
    s_log_len = 0U;
    s_log_text[0] = '\0';

    /* 底部选择栏（下方是功能选择区） */
    lv_obj_t *bar = lv_obj_create(s_home_screen);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(bar, lv_color_hex(MONITOR_PANEL_COLOR), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(bar, 0, 0);
    lv_obj_set_width(bar, LV_PCT(100));
    lv_obj_set_height(bar, 48);
    lv_obj_align(bar, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_layout(bar, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(bar, 12, 0);

    s_home_menu_btn = ui_add_menu_button(bar, "设备监测");
    lv_obj_add_event_cb(s_home_menu_btn, home_menu_cb, LV_EVENT_CLICKED, NULL);

    ui_add_logo_background(s_home_screen);        /* 最后加：水印最顶层 */
}

static void ui_build_device(void)
{
    s_dev_screen = lv_obj_create(NULL);
    ui_style_screen(s_dev_screen);
    ui_add_title(s_dev_screen, "设备监测");

    s_dev_page_count = (module_count + DEV_PAGE_SIZE - 1U) / DEV_PAGE_SIZE;
    if (s_dev_page_count == 0U) s_dev_page_count = 1U;
    s_dev_page = 0U;

    /* 按当前板型的列表长度建行，列表序号映射回全局设备编号。 */
    lv_obj_t *list = lv_obj_create(s_dev_screen);
    lv_obj_clear_flag(list, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(list, 0, 0);
    lv_obj_set_style_pad_all(list, 5, 0);
    lv_obj_set_width(list, LV_PCT(100));
    lv_obj_align(list, LV_ALIGN_TOP_MID, 0, 34);
    lv_obj_set_layout(list, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list, 5, 0);

    for (uint32_t pos = 0U; pos < module_count; ++pos)
    {
        ModuleIndex dev = Monitor_GetDeviceIndex(pos);

        lv_obj_t *row = lv_obj_create(list);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(row, lv_color_hex(MONITOR_PANEL_COLOR), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(row, 8, 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_pad_hor(row, 12, 0);
        lv_obj_set_width(row, LV_PCT(100));
        lv_obj_set_height(row, 26);
        lv_obj_set_layout(row, LV_LAYOUT_FLEX);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        lv_obj_t *name = lv_label_create(row);
        lv_label_set_text(name, module_device_meta[dev].name != NULL ?
                                module_device_meta[dev].name : "Unnamed");
        lv_obj_set_style_text_font(name, &monitor_font_cn, 0);
        lv_obj_set_style_text_color(name, lv_color_hex(MONITOR_TEXT_COLOR), 0);
        lv_obj_set_flex_grow(name, 1);
        s_dev_name[pos] = name;

        s_dev_dot[pos] = ui_add_dot(row, MONITOR_OFFLINE_COLOR);

        s_dev_status[pos] = lv_label_create(row);
        lv_label_set_text(s_dev_status[pos], s_txt_offline);
        lv_obj_set_style_text_font(s_dev_status[pos], &monitor_font_cn, 0);
        lv_obj_set_style_text_color(s_dev_status[pos], lv_color_hex(MONITOR_OFFLINE_COLOR), 0);

        s_dev_row[pos] = row;
        s_dev_order[pos] = dev;                   /* 紧凑显示位映射回全局设备下标 */
    }

    /* 底部：翻页提示 + 页码 + 返回按钮 */
    lv_obj_t *foot = lv_obj_create(s_dev_screen);
    lv_obj_clear_flag(foot, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(foot, lv_color_hex(MONITOR_PANEL_COLOR), 0);
    lv_obj_set_style_bg_opa(foot, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(foot, 0, 0);
    lv_obj_set_style_pad_hor(foot, 12, 0);
    lv_obj_set_width(foot, LV_PCT(100));
    lv_obj_set_height(foot, 48);
    lv_obj_align(foot, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_layout(foot, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(foot, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(foot, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t *hint = lv_label_create(foot);
    lv_label_set_text(hint, "上下翻页");
    lv_obj_set_style_text_font(hint, &monitor_font_cn, 0);
    lv_obj_set_style_text_color(hint, lv_color_hex(MONITOR_TEXT_DIM), 0);

    s_dev_page_label = lv_label_create(foot);
    lv_label_set_text(s_dev_page_label, "1/1");
    lv_obj_set_style_text_font(s_dev_page_label, &monitor_font_cn, 0);
    lv_obj_set_style_text_color(s_dev_page_label, lv_color_hex(MONITOR_TEXT_COLOR), 0);

    s_dev_back_btn = ui_add_menu_button(foot, "返回");
    lv_obj_add_event_cb(s_dev_back_btn, dev_back_cb, LV_EVENT_ALL, NULL);

    ui_dev_page_set(0U);                          /* 应用首页显隐 + 页码 */
    ui_add_logo_background(s_dev_screen);         /* 最后加：水印最顶层 */
}

void MonitorUiBuild(void)
{
    ui_build_home();
    ui_build_device();

    lv_group_t *g = lv_port_indev_get_group();
    lv_group_add_obj(g, s_home_menu_btn);
    lv_group_focus_obj(s_home_menu_btn);
    lv_screen_load(s_home_screen);
}

/* —————————————————————— 刷新 —————————————————————— */
static void ui_refresh_enable(void)
{
    Monitor_EnableState en = Monitor_GetEnableState();
    if (s_cache_valid && en == s_last_enable) return;
    s_last_enable = en;

    uint32_t color = ui_enable_color(en);
    const char *txt = ui_enable_text(en);

    if (s_home_s1_img != NULL)
        lv_obj_set_style_image_recolor(s_home_s1_img, lv_color_hex(color), 0);
    if (s_home_enable_label != NULL)
    {
        lv_label_set_text(s_home_enable_label, txt);
        lv_obj_set_style_text_color(s_home_enable_label, lv_color_hex(color), 0);
    }
}

static void ui_refresh_devices(void)
{
    /* 期望显示顺序：离线在前，组内保持设备下标序（稳定排序） */
    uint32_t order[MODULE_COUNT];
    uint32_t n = 0U;
    for (uint32_t i = 0U; i < module_count; ++i)
    {
        ModuleIndex dev = Monitor_GetDeviceIndex(i);
        if (!Monitor_GetDeviceOnline(dev)) order[n++] = dev;
    }
    for (uint32_t i = 0U; i < module_count; ++i)
    {
        ModuleIndex dev = Monitor_GetDeviceIndex(i);
        if (Monitor_GetDeviceOnline(dev)) order[n++] = dev;
    }

    /* 只有某显示位换了设备、或该设备状态变了才重刷这一行 */
    for (uint32_t pos = 0U; pos < module_count; ++pos)
    {
        uint32_t dev = order[pos];
        uint8_t on  = Monitor_GetDeviceOnline(dev);
        if (s_cache_valid && s_dev_order[pos] == dev && s_last_online[dev] == on)
            continue;

        s_dev_order[pos] = dev;
        s_last_online[dev] = on;

        uint32_t color = on ? MONITOR_ONLINE_COLOR : MONITOR_OFFLINE_COLOR;
        const char *txt  = on ? s_txt_online : s_txt_offline;

        if (s_dev_name[pos] != NULL)
            lv_label_set_text(s_dev_name[pos], module_device_meta[dev].name != NULL ?
                                              module_device_meta[dev].name : "Unnamed");
        if (s_dev_dot[pos] != NULL)
            lv_obj_set_style_bg_color(s_dev_dot[pos], lv_color_hex(color), 0);
        if (s_dev_status[pos] != NULL)
        {
            lv_label_set_text(s_dev_status[pos], txt);
            lv_obj_set_style_text_color(s_dev_status[pos], lv_color_hex(color), 0);
        }
    }
}

void MonitorUiTick(void)
{
    ui_refresh_enable();
    ui_refresh_devices();
    s_cache_valid = 1U;
}

void MonitorUi_AddLog(const char *text)
{
    const char *nl;
    size_t len, drop;

    if (text == NULL || text[0] == '\0') return;
    if (s_log_label == NULL) return;   /* 界面未构建 */

    len = strlen(text);
    if (len >= sizeof(s_log_text)) len = sizeof(s_log_text) - 1U;   /* 单条就截断 */

    /* 追加 "text\n"；放不下时从最旧的一整行开始丢，直到能容纳 */
    while ((size_t)s_log_len + len + 1U > sizeof(s_log_text))
    {
        nl = memchr(s_log_text, '\n', s_log_len);
        if (nl == NULL)                          /* 没有可丢的整行：直接清空 */
        {
            s_log_len = 0U;
            break;
        }
        drop = (size_t)(nl - s_log_text) + 1U;   /* 含 '\n' 的整行长度 */
        if (drop >= s_log_len)
        {
            s_log_len = 0U;
            break;
        }
        memmove(s_log_text, nl + 1, s_log_len - drop);
        s_log_len -= (uint16_t)drop;
    }

    if (s_log_len > 0U) s_log_text[s_log_len++] = '\n';
    memcpy(s_log_text + s_log_len, text, len);
    s_log_len += (uint16_t)len;
    s_log_text[s_log_len] = '\0';

    lv_label_set_text(s_log_label, s_log_text);
    if (s_log_body != NULL)
        lv_obj_scroll_to_y(s_log_body, LV_COORD_MAX, LV_ANIM_OFF);   /* 最新在底部 */
}
