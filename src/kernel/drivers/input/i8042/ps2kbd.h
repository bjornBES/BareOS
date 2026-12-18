/*
 * File: ps2kbd.h
 * File Created: 18 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 18 Dec 2026
 * Modified By: BjornBEs
 * -----
 * 
 */

#pragma once

#include "i8042.h"

#include "dev/devicet.h"

#include "drivers/input/serio/seriot.h"
#include "drivers/input/input_dev.h"

#include <types.h>
#include <binary.h>

status_t i8042_kbd_handler(input_dev_t *input_dev);

status_t i8042_kbd_probe(i8042_port_t *port);