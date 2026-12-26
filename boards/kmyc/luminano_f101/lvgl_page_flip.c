/*
 * SPDX-License-Identifier: Apache-2.0
 *
 * LVGL direct rendering for the F101 Sunxi display port. This is opt-in:
 * applications using display_write() retain the standard Zephyr path.
 */

#include <lvgl.h>
#include <zephyr/cache.h>
#include <zephyr/drivers/display.h>
#include <zephyr/drivers/display/display_sunxi.h>
#include <zephyr/init.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(luminano_flip, CONFIG_DISPLAY_LOG_LEVEL);

#define SCREEN DT_CHOSEN(zephyr_display)
#define WIDTH DT_PROP(SCREEN, width)
#define HEIGHT DT_PROP(SCREEN, height)
#define STRIDE (WIDTH * sizeof(uint16_t))
#define FRAME_BYTES (HEIGHT * STRIDE)

BUILD_ASSERT(CONFIG_LV_Z_VDB_SIZE == 100 && CONFIG_LV_Z_BITS_PER_PIXEL == 16);
BUILD_ASSERT(CONFIG_LV_Z_INIT_PRIORITY < 99);
BUILD_ASSERT(CONFIG_DISPLAY_SUNXI_FB_DIV == 1);

static const struct device *const screen = DEVICE_DT_GET(SCREEN);
static uint8_t *front;
static uint8_t *back;
static unsigned int frames;

#ifdef CONFIG_LUMINANO_LVGL_LANDSCAPE
#include "lvgl_landscape.h"

static uint16_t spare[WIDTH * HEIGHT] __aligned(64) __attribute__((section(".luminano_scanout")));
#endif

static void present(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
#ifdef CONFIG_LUMINANO_LVGL_LANDSCAPE
	landscape_mark(area->x1, area->y1, area->x2, area->y2);
#else
	ARG_UNUSED(area);
#endif

	/* LVGL may flush several dirty rectangles before a single frame is complete. */
	if (!lv_display_flush_is_last(display)) {
		lv_display_flush_ready(display);
		return;
	}

#ifdef CONFIG_LUMINANO_LVGL_LANDSCAPE
	landscape_copy((const uint16_t *)pixels, (uint16_t *)back);
	pixels = back;
#else
	if (pixels != back) {
		LOG_ERR("Unexpected LVGL scanout buffer");
		lv_display_flush_ready(display);
		return;
	}
#endif

	const struct display_sunxi_rgb image = {
		.data = pixels,
		.width = WIDTH,
		.height = HEIGHT,
		.stride = STRIDE,
		.nonblock = false,
	};
	/* Clean changes from both this frame and the previous flip. */
	int ret = sys_cache_data_flush_range(pixels, FRAME_BYTES);

	if (ret == 0) {
		/* Blocking submit waits for the DE to latch the address at vblank. */
		ret = display_sunxi_show_rgb(screen, &image);
	}
	if (ret == 0) {
#ifdef CONFIG_LUMINANO_LVGL_LANDSCAPE
		landscape_latched();
#endif
		back = front;
		front = pixels;
		frames++;
		if (frames <= 2 || frames == 100) {
			LOG_INF("Frame %u latched, scanout %p", frames, (void *)front);
		}
	} else {
		LOG_ERR("Display commit failed: %d", ret);
	}
	lv_display_flush_ready(display);
}

static int init_page_flip(void)
{
	lv_display_t *display = lv_display_get_default();
	uint32_t stride;

	if (!device_is_ready(screen) || !display ||
	    lv_display_get_color_format(display) != LV_COLOR_FORMAT_RGB565 ||
	    lv_display_get_horizontal_resolution(display) != WIDTH ||
	    lv_display_get_vertical_resolution(display) != HEIGHT) {
		LOG_ERR("Missing full-size RGB565 display");
		return -ENODEV;
	}

	lv_draw_buf_t *draw = lv_display_get_buf_active(display);

	front = display_sunxi_framebuffer(screen, &stride);
	if (!draw || !draw->data || draw->data_size < FRAME_BYTES || !front ||
	    draw->data == front || stride != STRIDE || draw->header.stride != STRIDE) {
		LOG_ERR("Invalid RGB565 buffer layout");
		return -EINVAL;
	}

#ifdef CONFIG_LUMINANO_LVGL_LANDSCAPE
	/* Keep the panel and its input driver in native coordinates. LVGL
	 * converts touches to (panel_y, WIDTH - 1 - panel_x) for this rotation.
	 */
	back = (uint8_t *)spare;
	landscape_mark(0, 0, HEIGHT - 1, WIDTH - 1);
	lv_display_set_buffers(display, draw->data, NULL, FRAME_BYTES,
			       LV_DISPLAY_RENDER_MODE_DIRECT);
	lv_display_set_rotation(display, LV_DISPLAY_ROTATION_270);
	LOG_INF("Landscape %ux%u, RGB565", HEIGHT, WIDTH);
#else
	/* The initial scanout must be the second buffer, never the first target. */
	back = draw->data;
	lv_display_set_buffers(display, back, front, FRAME_BYTES, LV_DISPLAY_RENDER_MODE_DIRECT);
#endif
	lv_display_set_flush_cb(display, present);
	LOG_INF("RGB565 direct, two %u-byte buffers at %p and %p",
		(unsigned int)FRAME_BYTES, (void *)back, (void *)front);
	return 0;
}

SYS_INIT(init_page_flip, APPLICATION, 99);
