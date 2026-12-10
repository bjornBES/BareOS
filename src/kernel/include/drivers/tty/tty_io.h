/*
 * File: tty_io.h
 * File Created: 09 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 09 Dec 2026
 * Modified By: BjornBEs
 * -----
 * 
 */

#pragma once

#include "ttyt.h"
#include <types.h>

status_t tty_standard_install(tty_driver_t *driver, tty_struct_t *tty);
