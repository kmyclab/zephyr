/* SPDX-License-Identifier: Apache-2.0 */

/* Put the spare scanout after initialized data to avoid a frame-sized hole
 * in the flat image loaded from SPI NOR. The first flush fills every tile.
 */
SECTION_PROLOGUE(luminano_scanout, (NOLOAD),)
{
	*(.luminano_scanout)
} GROUP_LINK_IN(RAMABLE_REGION)
