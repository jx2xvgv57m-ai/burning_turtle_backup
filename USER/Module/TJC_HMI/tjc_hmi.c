#include "tjc_hmi.h"
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#define TJC_HMI_LOG_LINES 6U
#define TJC_HMI_LOG_LINE_BYTES 32U
#define TJC_HMI_COMMAND_BYTES 512U
#define TJC_HMI_RX_BYTES 512U

typedef enum
{
    HMI_HOME = 0,
    HMI_DEVICES = 1
} TjcHmi_View;
typedef struct
{
    uint16_t id;
    uint8_t state;
    char name[TJC_HMI_NAME_BYTES + 1U];
} TjcHmi_Device;
typedef struct
{
    TjcHmi_Device devices[TJC_HMI_MAX_DEVICES];
    uint8_t device_count;
    uint8_t enable, view, list_page, dirty, initialized;
    char logs[TJC_HMI_LOG_LINES][TJC_HMI_LOG_LINE_BYTES + 1U];
    uint8_t log_count;
    TjcHmi_Device rows[4];
    uint8_t row_count, frame_view, frame_page, frame_pages, frame_enable;
    char frame_log[225];
    char command[TJC_HMI_COMMAND_BYTES];
    size_t command_len, tx_offset;
    uint8_t stage, waiting, retries, force_restart;
    uint32_t sent_at, next_at;
    uint8_t rx[32], rx_len;
    TjcHmi_Stats stats;
} TjcHmi_Context;

static TjcHmi_Context screen;
static UART_Port screen_port;
static ModuleIndex screen_index;
static uint8_t registered, started;
static UART_Status transmit_status;
static volatile uint8_t receive_ring[TJC_HMI_RX_BYTES];
static volatile uint16_t receive_head, receive_tail;
static volatile uint32_t receive_dropped;

/* 来自本次HMI的18像素正文GB2312字库；相同字宽区间合并，不依赖额外字库头文件。 */
static const uint8_t ascii_width[95] = {
    4, 4,  6, 9, 8,  12, 12, 4,  5,  5,  6, 10, 3,  6, 3,  6,  8,  8, 8, 8, 8, 8,  8,  8,
    8, 8,  3, 3, 10, 10, 10, 7,  14, 10, 9, 9,  11, 8, 7,  10, 11, 4, 6, 9, 7, 14, 11, 11,
    9, 11, 9, 8, 8,  10, 9,  14, 9,  8,  9, 5,  6,  5, 10, 6,  4,  8, 9, 7, 9, 8,  5,  9,
    9, 4,  4, 8, 4,  13, 9,  9,  9,  9,  5, 6,  5,  9, 7,  11, 7,  7, 7, 5, 4, 5,  10};
static const struct
{
    uint16_t first, last;
    uint8_t width;
} gb_width_ranges[] = {
    {4U, 4U, 5U},       {5U, 6U, 6U},      {9U, 9U, 6U},      {11U, 11U, 8U},    {12U, 12U, 11U},
    {31U, 33U, 10U},    {34U, 34U, 12U},   {35U, 36U, 10U},   {37U, 37U, 9U},    {38U, 38U, 11U},
    {40U, 40U, 10U},    {42U, 42U, 12U},   {43U, 43U, 10U},   {45U, 46U, 10U},   {49U, 52U, 8U},
    {53U, 54U, 10U},    {55U, 55U, 12U},   {56U, 56U, 10U},   {57U, 58U, 8U},    {59U, 60U, 10U},
    {61U, 61U, 12U},    {62U, 63U, 10U},   {64U, 65U, 11U},   {66U, 66U, 6U},    {67U, 67U, 4U},
    {68U, 68U, 6U},     {71U, 71U, 8U},    {74U, 74U, 18U},   {75U, 75U, 7U},    {76U, 76U, 17U},
    {77U, 77U, 12U},    {78U, 78U, 11U},   {79U, 79U, 8U},    {80U, 80U, 9U},    {81U, 83U, 8U},
    {84U, 84U, 9U},     {85U, 86U, 8U},    {88U, 88U, 12U},   {91U, 92U, 7U},    {94U, 109U, 4U},
    {160U, 161U, 4U},   {172U, 173U, 4U},  {186U, 187U, 4U},  {365U, 375U, 4U},  {462U, 469U, 4U},
    {470U, 470U, 10U},  {471U, 471U, 9U},  {472U, 472U, 7U},  {473U, 473U, 10U}, {474U, 474U, 8U},
    {475U, 475U, 9U},   {476U, 477U, 11U}, {478U, 478U, 4U},  {479U, 479U, 9U},  {480U, 480U, 10U},
    {482U, 482U, 11U},  {483U, 483U, 8U},  {484U, 485U, 11U}, {486U, 486U, 9U},  {487U, 489U, 8U},
    {490U, 490U, 12U},  {491U, 491U, 9U},  {492U, 492U, 12U}, {493U, 493U, 11U}, {494U, 501U, 4U},
    {502U, 502U, 9U},   {503U, 504U, 8U},  {505U, 505U, 9U},  {506U, 507U, 7U},  {508U, 509U, 9U},
    {510U, 510U, 4U},   {511U, 512U, 8U},  {513U, 513U, 9U},  {514U, 514U, 8U},  {515U, 515U, 7U},
    {516U, 516U, 9U},   {517U, 517U, 10U}, {518U, 519U, 9U},  {520U, 520U, 7U},  {521U, 521U, 8U},
    {522U, 522U, 11U},  {523U, 523U, 8U},  {524U, 524U, 11U}, {525U, 525U, 12U}, {526U, 563U, 4U},
    {564U, 564U, 10U},  {565U, 566U, 9U},  {567U, 567U, 7U},  {568U, 568U, 11U}, {569U, 570U, 8U},
    {571U, 571U, 13U},  {572U, 572U, 8U},  {573U, 574U, 11U}, {575U, 575U, 9U},  {576U, 576U, 10U},
    {578U, 580U, 11U},  {581U, 582U, 9U},  {583U, 583U, 8U},  {584U, 584U, 9U},  {585U, 585U, 11U},
    {586U, 586U, 9U},   {587U, 587U, 11U}, {588U, 588U, 10U}, {590U, 590U, 15U}, {591U, 591U, 11U},
    {592U, 592U, 12U},  {593U, 594U, 9U},  {595U, 595U, 15U}, {596U, 596U, 9U},  {597U, 611U, 4U},
    {612U, 612U, 8U},   {613U, 613U, 9U},  {614U, 614U, 8U},  {615U, 615U, 6U},  {616U, 618U, 8U},
    {619U, 619U, 11U},  {620U, 620U, 7U},  {621U, 622U, 9U},  {623U, 624U, 8U},  {625U, 625U, 11U},
    {626U, 629U, 9U},   {630U, 630U, 7U},  {631U, 631U, 6U},  {632U, 632U, 7U},  {633U, 633U, 11U},
    {634U, 634U, 7U},   {635U, 636U, 9U},  {637U, 637U, 12U}, {638U, 638U, 13U}, {639U, 639U, 9U},
    {640U, 640U, 11U},  {641U, 641U, 8U},  {642U, 642U, 7U},  {643U, 643U, 12U}, {644U, 644U, 8U},
    {645U, 657U, 4U},   {658U, 665U, 8U},  {666U, 669U, 4U},  {670U, 682U, 9U},  {683U, 683U, 8U},
    {684U, 693U, 4U},   {731U, 754U, 4U},  {755U, 755U, 10U}, {756U, 756U, 8U},  {757U, 757U, 10U},
    {758U, 766U, 8U},   {767U, 767U, 10U}, {768U, 770U, 8U},  {771U, 771U, 10U}, {772U, 774U, 8U},
    {775U, 775U, 10U},  {776U, 778U, 8U},  {779U, 779U, 10U}, {780U, 782U, 8U},  {783U, 783U, 10U},
    {784U, 790U, 8U},   {791U, 791U, 10U}, {792U, 798U, 8U},  {799U, 799U, 10U}, {800U, 806U, 8U},
    {807U, 807U, 10U},  {808U, 814U, 8U},  {815U, 815U, 10U}, {816U, 830U, 8U},  {831U, 1409U, 4U},
    {5165U, 5169U, 4U},
};
static unsigned HmiGlyphWidth(const unsigned char *glyph, size_t length)
{
    if (length == 1U) return ascii_width[glyph[0] - 32U];
    uint16_t code = (uint16_t)((glyph[0] - 0xA1U) * 94U + glyph[1] - 0xA1U);
    size_t low = 0U, high = sizeof(gb_width_ranges) / sizeof(gb_width_ranges[0]);
    while (low < high)
    {
        size_t mid = low + (high - low) / 2U;
        if (code < gb_width_ranges[mid].first)
            high = mid;
        else if (code > gb_width_ranges[mid].last)
            low = mid + 1U;
        else
            return gb_width_ranges[mid].width;
    }
    return 14U;
}

#define ACK_TIMEOUT_MS 120u
#define REFRESH_MS 250u
#define COLOR_TEXT 59229u
#define COLOR_DIM 35988u
#define COLOR_GREEN 11886u
#define COLOR_RED 57959u
#define COLOR_YELLOW 63009u

/* 中文采用显式GB2312字节，不依赖编译器的执行字符集。 */
static const char *const enable_text[4] = {"\xCA\xA7\xC4\xDC", "\xCA\xB9\xC4\xDC", "auto",
                                           "\xCE\xB4\xD6\xAA"};
static const char *const state_text[3] = {"\xCE\xB4\xD6\xAA", "\xC0\xEB\xCF\xDF", "\xD4\xDA\xCF\xDF"};
static const char connected[] = "\xD2\xD1\xC1\xAC\xBD\xD3";

static bool HmiDue(uint32_t now, uint32_t when)
{
    return (int32_t)(now - when) >= 0;
}
static uint16_t HmiEnableColor(uint8_t value)
{
    static const uint16_t colors[4] = {COLOR_RED, COLOR_GREEN, COLOR_YELLOW, COLOR_DIM};
    return colors[value < 4 ? value : 3];
}
static uint16_t HmiStateColor(uint8_t value)
{
    static const uint16_t colors[3] = {COLOR_DIM, COLOR_RED, COLOR_GREEN};
    return colors[value < 3 ? value : 0];
}
static size_t HmiGbChar(const unsigned char *s)
{
    if (*s >= 32u && *s <= 126u) return 1u;
    if (*s >= 0xA1u && *s <= 0xF7u && s[1] >= 0xA1u && s[1] <= 0xFEu) return 2u;
    return 0u;
}
static bool HmiCopyName(char *dst, const char *src)
{
    size_t n = 0;
    const unsigned char *s = (const unsigned char *)src;
    if (!src) return false;
    while (*s)
    {
        size_t step = HmiGbChar(s);
        if (!step || n + step > TJC_HMI_NAME_BYTES) return false;
        memcpy(dst + n, s, step);
        n += step;
        s += step;
    }
    dst[n] = '\0';
    return true;
}
static void HmiChanged(TjcHmi_Context *ui)
{
    ui->dirty = 1;
}

static void HmiInit(TjcHmi_Context *ui)
{
    memset(ui, 0, sizeof(*ui));
    ui->enable = TJC_HMI_ENABLE_UNKNOWN;
    ui->dirty = 1U;
    ui->next_at = HAL_GetTick();
}
static void HmiSetEnable(TjcHmi_Context *ui, TjcHmi_Enable enable)
{
    if ((unsigned)enable > TJC_HMI_ENABLE_UNKNOWN) enable = TJC_HMI_ENABLE_UNKNOWN;
    if (ui->enable != (uint8_t)enable)
    {
        ui->enable = (uint8_t)enable;
        HmiChanged(ui);
    }
}
static bool HmiSetDevice(TjcHmi_Context *ui, uint16_t id, const char *name, TjcHmi_DeviceState state)
{
    TjcHmi_Device next;
    uint8_t i;
    if (id == 0u || (unsigned)state > TJC_HMI_ONLINE || !HmiCopyName(next.name, name)) return false;
    next.id = id;
    next.state = (uint8_t)state;
    for (i = 0; i < ui->device_count; ++i)
        if (ui->devices[i].id == id) break;
    if (i == TJC_HMI_MAX_DEVICES) return false;
    if (i == ui->device_count) ++ui->device_count;
    ui->devices[i] = next;
    HmiChanged(ui);
    return true;
}
static bool HmiRemoveDevice(TjcHmi_Context *ui, uint16_t id)
{
    for (uint8_t i = 0; i < ui->device_count; ++i)
        if (ui->devices[i].id == id)
        {
            for (uint8_t j = i + 1; j < ui->device_count; ++j)
                ui->devices[j - 1] = ui->devices[j];
            --ui->device_count;
            HmiChanged(ui);
            return true;
        }
    return false;
}
static void HmiClearDevices(TjcHmi_Context *ui)
{
    ui->device_count = 0;
    ui->list_page = 0;
    HmiChanged(ui);
}
static void HmiClearLog(TjcHmi_Context *ui)
{
    ui->log_count = 0;
    HmiChanged(ui);
}
static void HmiPushLog(TjcHmi_Context *ui, const char *line, size_t len)
{
    if (ui->log_count == TJC_HMI_LOG_LINES)
    {
        memmove(ui->logs, ui->logs + 1, (TJC_HMI_LOG_LINES - 1) * sizeof(ui->logs[0]));
        --ui->log_count;
    }
    memcpy(ui->logs[ui->log_count], line, len);
    ui->logs[ui->log_count][len] = '\0';
    ++ui->log_count;
}
static void HmiLogGb2312(TjcHmi_Context *ui, const char *message)
{
    char line[TJC_HMI_LOG_LINE_BYTES + 1];
    size_t n = 0;
    unsigned pixels = 0;
    const unsigned char *s = (const unsigned char *)message;
    if (!message) return;
    while (*s)
    {
        if (*s == '\r' || *s == '\n')
        {
            unsigned char first = *s++;
            if (first == '\r' && *s == '\n') ++s;
            HmiPushLog(ui, line, n);
            n = 0;
            pixels = 0;
            continue;
        }
        size_t step = HmiGbChar(s);
        unsigned width;
        const unsigned char replacement = '?';
        const unsigned char *glyph = s;
        if (!step)
        {
            step = 1;
            glyph = &replacement;
        }
        width = HmiGlyphWidth(glyph, step);
        if (n && (pixels + width > 120u || n + step > TJC_HMI_LOG_LINE_BYTES))
        {
            HmiPushLog(ui, line, n);
            n = 0;
            pixels = 0;
        }
        memcpy(line + n, glyph, step);
        n += step;
        pixels += width;
        s += step;
    }
    if (n || !ui->log_count) HmiPushLog(ui, line, n);
    HmiChanged(ui);
}
static void HmiRefresh(TjcHmi_Context *ui)
{
    HmiChanged(ui);
    ui->force_restart = 1;
}
static const TjcHmi_Stats *HmiGetStats(const TjcHmi_Context *ui)
{
    return &ui->stats;
}

/* 按屏幕指令规则转义换行、引号和反斜杠，每次写入前检查容量。 */
static bool HmiQuoteText(char *dst, size_t cap, const char *src)
{
    size_t n = 0;
    const unsigned char *s = (const unsigned char *)src;
    while (*s)
    {
        unsigned char b = *s++;
        if (b == '\r' || b == '\n' || b == '"' || b == '\\')
        {
            if (n + 2 >= cap) return false;
            dst[n++] = '\\';
            dst[n++] = (b == '\r' || b == '\n') ? 'r' : (char)b;
        }
        else
        {
            if (n + 1 >= cap) return false;
            dst[n++] = (char)b;
        }
    }
    dst[n] = '\0';
    return true;
}
static bool HmiCmdText(TjcHmi_Context *ui, const char *target, const char *value)
{
    char escaped[450];
    int n;
    if (!HmiQuoteText(escaped, sizeof(escaped), value)) return false;
    n = snprintf(ui->command, sizeof(ui->command), "%s.txt=\"%s\"", target, escaped);
    return n >= 0 && (size_t)n + 3 < sizeof(ui->command);
}
static bool HmiCmdNum(TjcHmi_Context *ui, const char *target, const char *attr, unsigned value)
{
    int n = snprintf(ui->command, sizeof(ui->command), "%s.%s=%u", target, attr, value);
    return n >= 0 && (size_t)n + 3 < sizeof(ui->command);
}
static unsigned HmiRank(uint8_t state)
{
    return state == TJC_HMI_OFFLINE ? 0u : state == TJC_HMI_UNKNOWN ? 1u : 2u;
}
static void HmiSnapshot(TjcHmi_Context *ui)
{
    uint8_t order[TJC_HMI_MAX_DEVICES], count = 0;
    for (unsigned r = 0; r < 3; ++r)
        for (uint8_t i = 0; i < ui->device_count; ++i)
            if (HmiRank(ui->devices[i].state) == r) order[count++] = i;
    ui->frame_pages = (uint8_t)((count + 3u) / 4u);
    if (!ui->frame_pages) ui->frame_pages = 1;
    if (ui->list_page >= ui->frame_pages) ui->list_page = (uint8_t)(ui->frame_pages - 1);
    ui->frame_page = ui->list_page;
    ui->frame_view = ui->view;
    ui->frame_enable = ui->enable;
    ui->row_count = 0;
    memset(ui->rows, 0, sizeof(ui->rows));
    for (uint8_t i = (uint8_t)(ui->frame_page * 4u); i < count && ui->row_count < 4; ++i)
        ui->rows[ui->row_count++] = ui->devices[order[i]];
    size_t n = 0;
    for (uint8_t i = 0; i < ui->log_count; ++i)
    {
        size_t len = strlen(ui->logs[i]);
        if (i) ui->frame_log[n++] = '\r';
        memcpy(ui->frame_log + n, ui->logs[i], len);
        n += len;
    }
    ui->frame_log[n] = '\0';
    ui->dirty = 0;
}
static unsigned HmiLastStage(const TjcHmi_Context *ui)
{
    return ui->frame_view == HMI_HOME ? 7u : 24u;
}
static bool HmiPrepare(TjcHmi_Context *ui)
{
    const char *page = ui->frame_view == HMI_HOME ? "home" : "dev";
    char target[32];
    if (ui->stage == 0)
    {
        strcpy(ui->command, "bkcmd=3");
        return true;
    }
    if (ui->stage == 1)
    {
        strcpy(ui->command, "sys0=0");
        return true;
    }
    if (ui->stage == 2)
    {
        snprintf(target, sizeof(target), "%s.tLink", page);
        return HmiCmdText(ui, target, connected);
    }
    if (ui->stage == 3)
    {
        snprintf(target, sizeof(target), "%s.tLink", page);
        return HmiCmdNum(ui, target, "pco", COLOR_GREEN);
    }
    if (ui->frame_view == HMI_HOME)
    {
        if (ui->stage == 4)
        {
            static const uint8_t pics[4] = {3, 4, 5, 2};
            return HmiCmdNum(ui, "home.pS1", "pic", pics[ui->frame_enable]);
        }
        if (ui->stage == 5) return HmiCmdText(ui, "home.tState", enable_text[ui->frame_enable]);
        if (ui->stage == 6) return HmiCmdNum(ui, "home.tState", "pco", HmiEnableColor(ui->frame_enable));
        return HmiCmdText(ui, "home.tLog", ui->frame_log);
    }
    if (ui->stage == 4)
    {
        char label[16];
        snprintf(label, sizeof(label), "%u/%u", ui->frame_page + 1u, ui->frame_pages);
        return HmiCmdText(ui, "dev.tPage", label);
    }
    unsigned row = (ui->stage - 5u) / 5u, field = (ui->stage - 5u) % 5u;
    bool present = row < ui->row_count;
    uint8_t state = present ? ui->rows[row].state : TJC_HMI_UNKNOWN;
    snprintf(target, sizeof(target), "dev.t%c%u", field < 2 ? 'N' : field < 4 ? 'S' : 'D', row);
    if (field == 0) return HmiCmdText(ui, target, present ? ui->rows[row].name : "");
    if (field == 1) return HmiCmdNum(ui, target, "pco", present ? COLOR_TEXT : COLOR_DIM);
    if (field == 2) return HmiCmdText(ui, target, present ? state_text[state] : "");
    return HmiCmdNum(ui, target, "pco", HmiStateColor(state));
}
static void HmiPoll(TjcHmi_Context *ui, uint32_t now)
{
    if (ui->waiting)
    {
        if ((uint32_t)(now - ui->sent_at) < ACK_TIMEOUT_MS) return;
        ++ui->stats.timeouts;
        ui->waiting = 0U;
        ui->tx_offset = 0U;
        if (++ui->retries > 2U)
        {
            ui->retries = 0U;
            ui->initialized = 0U;
            ui->stage = 0U;
            ui->command_len = 0U;
            ui->next_at = now + 500U;
            return;
        }
    }
    if (!HmiDue(now, ui->next_at)) return;
    if (ui->command_len == 0U)
    {
        if (ui->force_restart && ui->initialized)
        {
            ui->stage = 1U;
            ui->force_restart = 0U;
        }
        if (ui->stage == 1U || !ui->initialized) HmiSnapshot(ui);
        if (!HmiPrepare(ui))
        {
            ui->stats.last_error = 0xFFU;
            return;
        }
        size_t length = strlen(ui->command);
        ui->command[length++] = (char)0xFF;
        ui->command[length++] = (char)0xFF;
        ui->command[length++] = (char)0xFF;
        ui->command_len = length;
        ui->tx_offset = 0U;
    }
    size_t remaining = ui->command_len - ui->tx_offset;
    uint16_t length = (uint16_t)(remaining > BSP_UART_MAX_DATA_SIZE ? BSP_UART_MAX_DATA_SIZE : remaining);
    transmit_status = UARTTransmit(screen_port, (const uint8_t *)ui->command + ui->tx_offset, length);
    if (transmit_status != UART_STATUS_OK)
    {
        if (transmit_status == UART_STATUS_BUSY) ++ui->stats.busy;
        return;
    }
    ui->tx_offset += length;
    /* 全部片段交给BSP后才等待命令应答，避免长日志在发送中途超时重试。 */
    if (ui->tx_offset == ui->command_len)
    {
        ui->waiting = 1U;
        ui->sent_at = now;
        ++ui->stats.tx_commands;
    }
}
static void HmiAck(TjcHmi_Context *ui, uint8_t code)
{
    if (!ui->waiting) return;
    ui->waiting = 0;
    ui->command_len = 0;
    ui->retries = 0;
    if (code != 1)
    {
        ++ui->stats.command_errors;
        ui->stats.last_error = code;
        ui->initialized = 0;
        ui->stage = 0;
        ui->next_at = ui->sent_at + 500u;
        return;
    }
    ++ui->stats.ack_ok;
    if (ui->stage == 0)
    {
        ui->initialized = 1;
        ui->stage = 1;
        return;
    }
    if (ui->stage >= HmiLastStage(ui))
    {
        ui->stage = 1;
        ui->next_at = ui->sent_at + REFRESH_MS;
    }
    else
        ++ui->stage;
}
static void HmiNavigate(TjcHmi_Context *ui, uint8_t view, uint8_t arg)
{
    bool valid = false;
    if (view == 2 && arg <= 1)
    {
        ui->view = arg;
        valid = true;
    }
    if (view == 0x10 && arg <= 1 && ui->view == HMI_DEVICES)
    {
        unsigned pages = (ui->device_count + 3u) / 4u;
        if (!pages) pages = 1;
        if (arg && ui->list_page + 1u < pages) ++ui->list_page;
        if (!arg && ui->list_page) --ui->list_page;
        valid = true;
    }
    if (valid)
    {
        HmiRefresh(ui);
        ui->next_at = ui->sent_at;
    }
    else
        ++ui->stats.bad_events;
}
static size_t HmiNativeLength(uint8_t first)
{
    if (first == 0x66) return 5;
    if (first == 0x65) return 7;
    if (first == 0x71) return 8;
    switch (first)
    {
    case 0x00:
    case 0x01:
    case 0x02:
    case 0x03:
    case 0x04:
    case 0x05:
    case 0x11:
    case 0x12:
    case 0x1A:
    case 0x1B:
    case 0x1C:
    case 0x1D:
    case 0x1E:
    case 0x1F:
    case 0x20:
    case 0x23:
    case 0x24:
    case 0x86:
    case 0x87:
    case 0x88:
    case 0x89:
        return 4;
    default:
        return 0;
    }
}
static void HmiConsume(TjcHmi_Context *ui, size_t n)
{
    ui->rx_len = (uint8_t)(ui->rx_len - n);
    memmove(ui->rx, ui->rx + n, ui->rx_len);
}
static void HmiFeed(TjcHmi_Context *ui, const uint8_t *data, size_t len)
{
    for (size_t i = 0; i < len; ++i)
    {
        if (ui->rx_len == sizeof(ui->rx)) HmiConsume(ui, 1);
        ui->rx[ui->rx_len++] = data[i];
        while (ui->rx_len)
        {
            if (ui->rx[0] == 0xA5)
            {
                if (ui->rx_len < 2) break;
                if (ui->rx[1] != 0x5A)
                {
                    HmiConsume(ui, 1);
                    continue;
                }
                if (ui->rx_len < 6) break;
                uint8_t check = 0;
                for (unsigned j = 0; j < 5; ++j)
                    check ^= ui->rx[j];
                if (ui->rx[2] != 1 || check != ui->rx[5])
                {
                    ++ui->stats.bad_events;
                    HmiConsume(ui, 1);
                    continue;
                }
                HmiNavigate(ui, ui->rx[3], ui->rx[4]);
                HmiConsume(ui, 6);
                continue;
            }
            size_t expected = HmiNativeLength(ui->rx[0]);
            if (!expected)
            {
                HmiConsume(ui, 1);
                continue;
            }
            if (ui->rx_len < expected) break;
            if (ui->rx[expected - 1] != 0xFF || ui->rx[expected - 2] != 0xFF || ui->rx[expected - 3] != 0xFF)
            {
                HmiConsume(ui, 1);
                continue;
            }
            uint8_t code = ui->rx[0];
            if (code == 0x88)
            {
                ui->initialized = 0;
                ui->waiting = 0;
                ui->command_len = 0;
                ui->stage = 0;
                ui->next_at = ui->sent_at;
            }
            else if (code == 0x66 && ui->rx[1] <= 1)
                HmiNavigate(ui, 2, ui->rx[1]);
            else if (expected == 4 && code < 0x80)
                HmiAck(ui, code);
            HmiConsume(ui, expected);
        }
    }
}

/* BSP在中断中交付任意长度片段：单生产者/单消费者环形队列。 */
static void TjcHmiReceive(UART_RxFrame frame)
{
    if (frame.port != screen_port || frame.index != screen_index) return;
    for (uint16_t i = 0U; i < frame.length && i < BSP_UART_MAX_DATA_SIZE; ++i)
    {
        uint16_t next = (uint16_t)((receive_head + 1U) % TJC_HMI_RX_BYTES);
        if (next == receive_tail)
        {
            ++receive_dropped;
            continue;
        }
        receive_ring[receive_head] = frame.data[i];
        __DMB();
        receive_head = next;
    }
}

UART_Status TjcHmiInit(ModuleIndex index, UART_Port port)
{
    UART_Status status;
    if ((uint32_t)index >= MODULE_COUNT || index == MODULE_GIMBAL_COUNT || index == MODULE_CHASSIS_COUNT ||
        (uint32_t)port >= UART_PORT_COUNT || port == UART_PORT_5)
        return UART_STATUS_INVALID_ARGUMENT;
    if (registered)
    {
        if (index != screen_index || port != screen_port) return UART_STATUS_ALREADY_REGISTERED;
    }
    else
    {
        status = UARTRegister(index, port, TJC_HMI_BAUD, TjcHmiReceive);
        if (status != UART_STATUS_OK) return status;
        screen_port = port;
        screen_index = index;
        receive_head = 0U;
        receive_tail = 0U;
        receive_dropped = 0U;
        HmiInit(&screen);
        registered = 1U;
    }
    status = UARTInit(screen_port);
    started = status == UART_STATUS_OK;
    return status;
}

UART_Status TjcHmiUpdate(void)
{
    uint8_t received[64];
    if (!started) return UART_STATUS_NOT_STARTED;
    /* 一次最多处理一圈，避免持续噪声让任务饿死。 */
    for (size_t budget = 0U; budget < TJC_HMI_RX_BYTES;)
    {
        size_t length = 0U;
        while (length < sizeof(received) && receive_tail != receive_head)
        {
            __DMB();
            received[length++] = receive_ring[receive_tail];
            __DMB();
            receive_tail = (uint16_t)((receive_tail + 1U) % TJC_HMI_RX_BYTES);
        }
        if (length == 0U) break;
        budget += length;
        HmiFeed(&screen, received, length);
    }
    screen.stats.rx_dropped = receive_dropped;
    transmit_status = UART_STATUS_OK;
    HmiPoll(&screen, HAL_GetTick());
    return transmit_status;
}

void TjcHmiSetEnable(TjcHmi_Enable enable)
{
    HmiSetEnable(&screen, enable);
}
bool TjcHmiSetDevice(uint16_t id, const char *name_gb2312, TjcHmi_DeviceState state)
{
    return HmiSetDevice(&screen, id, name_gb2312, state);
}
bool TjcHmiRemoveDevice(uint16_t id)
{
    return HmiRemoveDevice(&screen, id);
}
void TjcHmiClearDevices(void)
{
    HmiClearDevices(&screen);
}
void TjcHmiLog(const char *message_gb2312)
{
    HmiLogGb2312(&screen, message_gb2312);
}
void TjcHmiClearLog(void)
{
    HmiClearLog(&screen);
}
void TjcHmiRefresh(void)
{
    HmiRefresh(&screen);
}
const TjcHmi_Stats *TjcHmiGetStats(void)
{
    return HmiGetStats(&screen);
}
