/*
 * File: args.h
 * File Created: 10 Dec 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 10 Dec 2026
 * Modified By: BjornBEs
 * -----
 *
 */

#pragma once

#define CONCAT_(a, b)                                                                                a##b
#define CONCAT(a, b)                                                                                 CONCAT_(a, b)

//

#define __COUNT_ARGS(_0, _1, _2, _3, _4, _5, _6, _7, _8, _9, _10, _11, _12, _13, _14, _15, _n, X...) _n
#define COUNT_ARGS(X...)                                                                             __COUNT_ARGS(, ##X, 15, 14, 13, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0)
