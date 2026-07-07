#pragma once

#include <driver/gpio.h>

/* Metalio Claw4 display (from main/boards/metalio-claw-4/config.h) */

#define METALIO_DISPLAY_WIDTH   720
#define METALIO_DISPLAY_HEIGHT  720

#define METALIO_LCD_RST_GPIO    GPIO_NUM_3
#define METALIO_LCD_BKLIGHT_GPIO GPIO_NUM_52
#define METALIO_LCD_BKLIGHT_INVERT false

#define METALIO_MIPI_DSI_LANE_NUM       2
#define METALIO_MIPI_DSI_LANE_MBPS      1000
#define METALIO_MIPI_DSI_DPI_CLK_MHZ    36

#define METALIO_MIPI_DSI_PHY_PWR_LDO_CHAN       3
#define METALIO_MIPI_DSI_PHY_PWR_LDO_VOLTAGE_MV 2500
