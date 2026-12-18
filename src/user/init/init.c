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

#include <sys/wait.h>

int main()
{
    pledge(PLEDGE_PROC | PLEDGE_STDIO);

    pid_t child = fork();
    if (child == 0)
    {
        write(2, (const void *)"Hello world from child\n", 24);
        
        _exit(10);

        write(2, (const void *)"This should not happen\n", 24);
        while (true)
        {
        }
    }
    
    write(2, (const void *)"Waiting for child\n", 19);

    int code;
    waitpid(child, &code, 0);

    write(2, (const void *)"Hello world from parent\n", 25);
    
    char buf[128];
    ssize_t len = read(0, buf, 127);
    write(2, (const void *)buf, len);
    while (true)
    {
    }

    return 0;
}
