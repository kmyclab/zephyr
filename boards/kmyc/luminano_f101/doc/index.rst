.. _luminano_f101:

LumiNano F101
#############

Overview
********

LumiNano F101 V2.6 is a display development board based on the Allwinner
F101S3-CXX with a XuanTie C907 core, 16 MiB of in-package PSRAM and a
16 MiB SPI NOR device. The board runs RV32 firmware from PSRAM. It uses
the sun252i_f101 SoC port in the YuzukiHD Zephyr fork.

Hardware
********

.. list-table::
   :header-rows: 1

   * - Function
     - Connection
     - Notes
   * - User LED
     - PD6, U1 pin 8
     - LED2 (USR), active high through R32. The alias is ``led0``.
   * - Power LED
     - 3.3 V
     - LED1 (PWR) indicates power independently of software.
   * - Console
     - TP1 GND, TP2 PB0 TX, TP3 PB1 RX
     - UART1, 115200 baud, 8 data bits, no parity, 1 stop bit.
   * - USB download
     - J1 and SW1
     - USB-C data cable and the FEL button.

UART4 TX shares PD6 with the user LED. Leave UART4 disabled. The base
configuration leaves the panel, touch controller and backlight disabled.
No screen or external LED is required for the first test.

Programming and debugging
*************************

From a west workspace with Zephyr at ``zephyr/`` and a C907-compatible
cross compiler configured, build the Blinky sample.

.. code-block:: console

   west build -b luminano_f101 -d build/blinky zephyr/samples/basic/blinky

Hold SW1 while connecting J1 to a USB host, then release SW1. Use xfel
v1.4.0 with F101-S3 support to initialize PSRAM and run the image.

.. code-block:: console

   xfel version
   xfel ddr f101-s3
   xfel write 0x40000000 build/blinky/zephyr/zephyr.bin
   xfel exec 0x40000000

This leaves SPI NOR unchanged. To run another sample, return to FEL
and repeat the steps above with the corresponding binary.

Expect USR to change state once per second with Blinky. For serial output,
connect TP1 and TP2 to ground and RX on a 3.3 V USB-to-UART adapter.
The application console is separate from the USB FEL connection.

Optional D101 A1 display
************************

With power disconnected, connect the 31-pin KMYC D101 A1 panel to FPC1.
The CC10128007-31C uses an ILI9881C controller. The shield selects a
four-lane RGB888 DSI link, PD9 for reset and PWM channel 2 on PD22 for
the backlight. It leaves touch disabled.

.. code-block:: console

   west build -b luminano_f101 --shield kmyc_d101_a1 -d build/display zephyr/samples/drivers/display

The display sample shows eight vertical bars, a grayscale ramp and a
white border at 800 x 1280 pixels.

LVGL with the GT9271 touch panel
********************************

The KMYC T101 GT9271 touch assembly has a separate six-pin connection.
Connect it with the board unpowered. J3 and U2 share I2C1 (PD0 SCL,
PD1 SDA), PD2 INT and PD3 RESET. Use the connector matching the assembly's
pin order. Select both shields to run the LVGL Widgets demo.

.. code-block:: console

   west update lvgl
   west build -b luminano_f101 --shield kmyc_d101_a1 --shield kmyc_t101_gt9271 -d build/widgets zephyr/samples/modules/lvgl/demos

The driver reads the controller identity and geometry without replacing
its factory settings. The LVGL pointer follows one contact. Check the
Profile, Analytics and Shop tabs and scroll through a list.

The default portrait build uses LVGL direct mode with two RGB565 buffers.
For landscape, turn the panel counterclockwise until its original top
edge is on the left. Build the same demo in a separate directory.

.. code-block:: console

   west build -b luminano_f101 --shield kmyc_d101_a1 --shield kmyc_t101_gt9271 -d build/widgets-landscape zephyr/samples/modules/lvgl/demos -- -DCONFIG_LUMINANO_LVGL_LANDSCAPE=y

LVGL lays out the widgets at 1280 x 800 and rotates pointer coordinates.
The landscape build uses one extra 2,048,000-byte RGB565 buffer in PSRAM
to rotate changed tiles into the two alternating 800 x 1280 scanout buffers.

The F101 presentation code submits the completed frame to the display
engine at vertical blank. The D101 A1 board overlay gives the display
engine priority 3 and limits CPU memory traffic to 350 MB/s. On the tested
board, switching pages with unrestricted CPU traffic caused horizontal
artifacts even when the reported FIFO underflow count was zero.

Use the serial shell to check the effective bus settings and display
counters. The driver's integer conversion reports 349 MB/s for the
350 MB/s setting.

.. code-block:: console

   mbus limit 39
   mbus prio 16
   display stats

References
**********

* `F101 Zephyr port <https://github.com/YuzukiHD/zephyr/tree/42bf766fab8ed26927ef0965989dfe680af66157>`_
* `F101 PSRAM initialization <https://yuzukihd.github.io/YuzukiNeko/boot/psram-init/>`_
* `xfel F101 support <https://github.com/xboot/xfel/blob/v1.4.0/chips/f101.c>`_
