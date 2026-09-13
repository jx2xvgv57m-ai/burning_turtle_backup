/** @file lv_port_disp.c
 * @brief LVGL v9 显示移植：直接复用 USER/Module/LCD 的 ST7789 驱动与 BSP SPI1。
 *
 * 屏幕为 ST7789V2，280x240 横屏（USE_HORIZONTAL=2），RGB565、高字节在前。
 * LVGL 使用 RGB565_SWAPPED 格式直接以“高字节在前”的顺序写缓冲，
 * flush 回调里无需再做字节交换，整块经 SPITransmit 发送即可。
 */
#include "lv_port_disp.h"
#include "lcd.h"
#include "bsp_spi.h"

#define DISP_HOR_RES LCD_W
#define DISP_VER_RES LCD_H

/* 单缓冲、20 行，280 * 20 * 2 = 11200 字节，小于 SPITransmit 的 uint16_t 上限。 */
#define DISP_BUF_ROWS 20U

static void disp_flush(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map);

void lv_port_disp_init(void)
{
    /* 前提：main/freertos 里已调用 MX_SPI1_Init() 和 LCD_Init()。 */
    lv_display_t *disp = lv_display_create(DISP_HOR_RES, DISP_VER_RES);
    lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565_SWAPPED);
    lv_display_set_flush_cb(disp, disp_flush);

    LV_ATTRIBUTE_MEM_ALIGN
    static uint8_t buf_1[DISP_HOR_RES * DISP_BUF_ROWS * 2U];
    lv_display_set_buffers(disp, buf_1, NULL, sizeof(buf_1), LV_DISPLAY_RENDER_MODE_PARTIAL);
}

static void disp_flush(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    uint32_t w = (uint32_t)(area->x2 - area->x1 + 1);
    uint32_t h = (uint32_t)(area->y2 - area->y1 + 1);
    uint32_t len = w * h * 2U;

    /* 设置写入窗口，结束时 DC 已置高、进入数据模式。 */
    LCD_Address_Set(area->x1, area->y1, area->x2, area->y2);

    /* 防御：确保数据模式（0x2C 之后 DC 应为高） */
    LCD_DC_Set();

    LCD_CS_Clr();
    uint32_t off = 0U;
    while (off < len)
    {
        uint32_t chunk = len - off;
        if (chunk > 512U) chunk = 512U;
        SPITransmit(SPI_BUS_1, &px_map[off], (uint16_t)chunk, 0xFFFFU);
        off += chunk;
    }
    LCD_CS_Set();

    lv_display_flush_ready(disp);
}
