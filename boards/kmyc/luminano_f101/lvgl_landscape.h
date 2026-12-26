/* SPDX-License-Identifier: Apache-2.0 */

#ifndef LUMINANO_LVGL_LANDSCAPE_H
#define LUMINANO_LVGL_LANDSCAPE_H

#include <stdint.h>

/* HEIGHT and WIDTH are physical panel dimensions. In the LVGL buffer
 * each row has HEIGHT pixels. The panel scans rows of WIDTH pixels.
 */
#define TILE 16
BUILD_ASSERT(WIDTH % TILE == 0 && HEIGHT % TILE == 0);

/* Each changed tile must reach both alternating scanout buffers. Only
 * consume an update after a successful latch, even if several areas in
 * the same frame overlap. The LVGL buffer always holds the latest pixels.
 */
static uint8_t pending[WIDTH / TILE][HEIGHT / TILE];

static void landscape_mark(unsigned int x1, unsigned int y1, unsigned int x2, unsigned int y2)
{
	for (unsigned int y = y1 / TILE; y <= y2 / TILE; y++) {
		for (unsigned int x = x1 / TILE; x <= x2 / TILE; x++) {
			pending[y][x] = 2;
		}
	}
}

static void landscape_copy(const uint16_t *src, uint16_t *dst)
{
	for (unsigned int y = 0; y < WIDTH; y += TILE) {
		for (unsigned int x = 0; x < HEIGHT; x += TILE) {
			if (!pending[y / TILE][x / TILE]) {
				continue;
			}

			/* Transpose a cache-sized block, writing contiguous rows.
			 * Logical (x,y) -> physical (WIDTH - 1 - y,x).
			 */
			for (unsigned int i = 0; i < TILE; i++) {
				uint16_t *row = dst + (x + i) * WIDTH + WIDTH - y - TILE;

				for (unsigned int j = 0; j < TILE; j++) {
					row[j] = src[(y + TILE - 1 - j) * HEIGHT + x + i];
				}
			}
		}
	}
}

static void landscape_latched(void)
{
	for (unsigned int y = 0; y < WIDTH / TILE; y++) {
		for (unsigned int x = 0; x < HEIGHT / TILE; x++) {
			if (pending[y][x]) {
				pending[y][x]--;
			}
		}
	}
}

#endif /* LUMINANO_LVGL_LANDSCAPE_H */
