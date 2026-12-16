/*
 * File: init.c
 * File Created: 04 Nov 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 04 Nov 2026
 * Modified By: BjornBEs
 * -----
 */

#include <stdio.h>
#include <unistd.h>

int main()
{
    write(1, (const void*)"\nHello world!!\n", 15);
    write(1, (const void*)"Hello world!!\n", 14);
    write(1, (const void*)"Hello world!!\n", 14);
    write(2, (const void*)"Hello world\n", 12);
    while (true)
    {
    }
    
    return 0;
}