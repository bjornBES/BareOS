/*
 * File: stringify.h
 * File Created: 10 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 10 Dec 2026
 * Modified By: BjornBEs
 * -----
 * 
 */

#pragma once

#define STRINGIFY_(x...)      #x
#define STRINGIFY(x...)       STRINGIFY_(x)

