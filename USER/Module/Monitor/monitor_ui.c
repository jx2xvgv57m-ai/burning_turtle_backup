/**
 * @file monitor_ui.c
 * @brief 监测器界面：桌面(使能占位) + 底部功能菜单 + 设备在线监测页 + 队徽水印。
 *
 * 交互：底部菜单/返回按钮加入 LVGL group，五向摇杆上(左)/下(右)移动焦点、
 * 中键进入/返回。队徽为预合成的 RGB565 水印（monitor_logo.h），在所有屏铺设，
 * 整体透明度由 MONITOR_LOGO_OPA 控制。
 */
#include "monitor_ui.h"
#include "monitor.h"
#include "lvgl.h"
#include "lv_port_indev.h"
#include "monitor_logo.h"

extern const lv_font_t monitor_font_cn;

/* —— 主题 —— */
#define MONITOR_BG_COLOR      0x10131AUL
#define MONITOR_PANEL_COLOR   0x1A2029UL
#define MONITOR_ACCENT_COLOR  0xF0771DUL
#define MONITOR_TEXT_COLOR    0xE7EAEFUL
#define MONITOR_TEXT_DIM      0x8A93A3UL
#define MONITOR_ONLINE_COLOR  0x2ECC71UL
#define MONITOR_OFFLINE_COLOR 0xE74C3CUL
#define MONITOR_LOGO_OPA      LV_OPA_30

/* —— 屏幕 —— */
static lv_obj_t *s_home_screen = NULL;
static lv_obj_t *s_dev_screen  = NULL;

/* —— 桌面控件 —— */
static lv_obj_t *s_home_enable_dot   = NULL;
static lv_obj_t *s_home_enable_label = NULL;
static lv_obj_t *s_home_menu_btn     = NULL;

/* —— 监测页控件 —— */
static lv_obj_t *s_dev_back_btn = NULL;
static lv_obj_t *s_dev_dot[MODULE_COUNT];
static lv_obj_t *s_dev_status[MODULE_COUNT];

/* —— 变化检测缓存 —— */
static uint8_t s_last_online[MODULE_COUNT];
static Monitor_EnableState s_last_enable = MONITOR_ENABLE_DISABLED;
static uint8_t s_cache_valid = 0U;

static const char *const s_txt_enabled  = "开启";
static const char *const s_txt_disabled = "关闭";
static const char *const s_txt_online   = "在线";
static const char *const s_txt_offline  = "离线";

static void ui_open_device(void);
static void ui_back_home(void);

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

static void ui_add_logo_background(lv_obj_t *scr)
{
    lv_obj_t *img = lv_image_create(scr);
    lv_image_set_src(img, &monitor_logo_img);
    lv_obj_align(img, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_image_opa(img, MONITOR_LOGO_OPA, 0);
    lv_obj_clear_flag(img, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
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
    else if (code == LV_EVENT_KEY && lv_event_get_key(e) == LV_KEY_LEFT)
    {
        ui_back_home();
    }
}

/* —————————————————————— 屏幕构建 —————————————————————— */
static void ui_build_home(void)
{
    s_home_screen = lv_screen_active();
    ui_style_screen(s_home_screen);
    ui_add_logo_background(s_home_screen);
    ui_add_title(s_home_screen, "车辆状态");

    /* 使能卡（占位）：一个字段，供后续接真实使能状态 */
    lv_obj_t *card = lv_obj_create(s_home_screen);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(card, lv_color_hex(MONITOR_PANEL_COLOR), 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(card, 12, 0);
    lv_obj_set_style_border_width(card, 0, 0);
    lv_obj_set_style_pad_all(card, 16, 0);
    lv_obj_set_size(card, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_align(card, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_layout(card, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(card, 8, 0);

    lv_obj_t *caption = lv_label_create(card);
    lv_label_set_text(caption, "使能");
    lv_obj_set_style_text_font(caption, &monitor_font_cn, 0);
    lv_obj_set_style_text_color(caption, lv_color_hex(MONITOR_TEXT_DIM), 0);

    lv_obj_t *row = lv_obj_create(card);
    ui_make_transparent(row);
    lv_obj_set_layout(row, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 8, 0);

    s_home_enable_dot = ui_add_dot(row, MONITOR_OFFLINE_COLOR);
    s_home_enable_label = lv_label_create(row);
    lv_label_set_text(s_home_enable_label, s_txt_disabled);
    lv_obj_set_style_text_font(s_home_enable_label, &monitor_font_cn, 0);
    lv_obj_set_style_text_color(s_home_enable_label, lv_color_hex(MONITOR_OFFLINE_COLOR), 0);

    /* 底部功能菜单（后续功能项在此继续追加即可） */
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
}

static void ui_build_device(void)
{
    s_dev_screen = lv_obj_create(NULL);
    ui_style_screen(s_dev_screen);
    ui_add_logo_background(s_dev_screen);
    ui_add_title(s_dev_screen, "设备监测");

    /* 设备列表：Module.h 的 module_device_meta[MODULE_COUNT] 驱动 */
    lv_obj_t *list = lv_obj_create(s_dev_screen);
    lv_obj_clear_flag(list, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(list, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(list, 0, 0);
    lv_obj_set_style_pad_all(list, 10, 0);
    lv_obj_set_width(list, LV_PCT(100));
    lv_obj_align(list, LV_ALIGN_TOP_MID, 0, 38);
    lv_obj_set_layout(list, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list, 6, 0);

    for (uint32_t i = 0U; i < MODULE_COUNT; ++i)
    {
        lv_obj_t *row = lv_obj_create(list);
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_style_bg_color(row, lv_color_hex(MONITOR_PANEL_COLOR), 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(row, 8, 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_pad_hor(row, 12, 0);
        lv_obj_set_width(row, LV_PCT(100));
        lv_obj_set_height(row, 34);
        lv_obj_set_layout(row, LV_LAYOUT_FLEX);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        lv_obj_t *name = lv_label_create(row);
        lv_label_set_text(name, module_device_meta[i].name);
        lv_obj_set_style_text_font(name, &monitor_font_cn, 0);
        lv_obj_set_style_text_color(name, lv_color_hex(MONITOR_TEXT_COLOR), 0);
        lv_obj_set_flex_grow(name, 1);

        s_dev_dot[i] = ui_add_dot(row, MONITOR_OFFLINE_COLOR);

        s_dev_status[i] = lv_label_create(row);
        lv_label_set_text(s_dev_status[i], s_txt_offline);
        lv_obj_set_style_text_font(s_dev_status[i], &monitor_font_cn, 0);
        lv_obj_set_style_text_color(s_dev_status[i], lv_color_hex(MONITOR_OFFLINE_COLOR), 0);
    }

    /* 底部：提示 + 返回按钮 */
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
    lv_label_set_text(hint, "中键返回");
    lv_obj_set_style_text_font(hint, &monitor_font_cn, 0);
    lv_obj_set_style_text_color(hint, lv_color_hex(MONITOR_TEXT_DIM), 0);

    s_dev_back_btn = ui_add_menu_button(foot, "返回");
    lv_obj_add_event_cb(s_dev_back_btn, dev_back_cb, LV_EVENT_ALL, NULL);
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

    uint32_t color = (en == MONITOR_ENABLE_ENABLED) ? MONITOR_ONLINE_COLOR : MONITOR_OFFLINE_COLOR;
    const char *txt = (en == MONITOR_ENABLE_ENABLED) ? s_txt_enabled : s_txt_disabled;

    if (s_home_enable_dot != NULL)
        lv_obj_set_style_bg_color(s_home_enable_dot, lv_color_hex(color), 0);
    if (s_home_enable_label != NULL)
    {
        lv_label_set_text(s_home_enable_label, txt);
        lv_obj_set_style_text_color(s_home_enable_label, lv_color_hex(color), 0);
    }
}

static void ui_refresh_devices(void)
{
    for (uint32_t i = 0U; i < MODULE_COUNT; ++i)
    {
        uint8_t on = Monitor_GetDeviceOnline(i);
        if (s_cache_valid && on == s_last_online[i]) continue;
        s_last_online[i] = on;

        uint32_t color = on ? MONITOR_ONLINE_COLOR : MONITOR_OFFLINE_COLOR;
        const char *txt = on ? s_txt_online : s_txt_offline;

        if (s_dev_dot[i] != NULL)
            lv_obj_set_style_bg_color(s_dev_dot[i], lv_color_hex(color), 0);
        if (s_dev_status[i] != NULL)
        {
            lv_label_set_text(s_dev_status[i], txt);
            lv_obj_set_style_text_color(s_dev_status[i], lv_color_hex(color), 0);
        }
    }
}

void MonitorUiTick(void)
{
    ui_refresh_enable();
    ui_refresh_devices();
    s_cache_valid = 1U;
}