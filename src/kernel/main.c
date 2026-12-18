/*
 * File: main.c
 * File Created: 23 Aug 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 23 Aug 2026
 * Modified By: BjornBEs
 * -----
 */

#include "init.h"

#include "acpi/fadt/fadt.h"

#include "resource/resource.h"

#include "dev/device.h"
#include "timer/timer.h"

#include "irq/irq.h"

#include "smp/smp.h"

#include "debug/debug.h"

#include "drivers/pci/pci.h"

#include "vfs/vfs.h"

#include "thread/thread.h"
#include "sched/sched.h"

#include "drivers/base/class.h"
#include "drivers/tty/vt/vt.h"
#include "drivers/tty/tty.h"
#include "drivers/platform/platform.h"

#include "memory.h"

#include <boot/params.h>

#define MODULE "main"

boot_params_t *main_boot_params;

extern void kernel_start_pid0();

NORETURN void kernel_main()
{
    ENTER_FUNC("", 0);

    trace_info(MODULE, "timer_now_ticks() = %lld\n", timer_now_ticks());
    trace_info(MODULE, "timer_now_ns()    = %lld\n", timer_now_ns());

    pci_initialize();

    trace_info(MODULE, "timer_now_ticks() = %lld\n", timer_now_ticks());
    trace_info(MODULE, "timer_now_ns()    = %lld\n", timer_now_ns());

    platform_device_t *platform_dev = kzmalloc(sizeof(platform_device_t));
    platform_dev->name = "i8042";
    platform_dev->dev.class = &platform_class;
    platform_device_register(platform_dev);

    irq_arch_enable();

    CALL_INITCALL_FUNCTIONS(INITCALL_LVL_PREUSER);

    device_debug();

    resource_dump(&mem_space.root);
    resource_dump(&io_space.root);
    resource_dump(&irq_space.root);

    kernel_start_pid0();

    for (;;)
    {
        ;
    }
}

THREAD_WARPER_NO_RETURN_ARG(kernel_main);

__init void kernel_early_main(boot_params_t *boot_params)
{
    main_boot_params = boot_params;

    CALL_INITCALL_FUNCTIONS(INITCALL_LVL_ARCHDONE);

    smp_init(main_boot_params);

    CALL_INITCALL_FUNCTIONS(INITCALL_LVL_SUBSYS);

    vfs_initialize();

    CALL_INITCALL_FUNCTIONS(INITCALL_LVL_ROOTFS);

    CALL_INITCALL_FUNCTIONS(INITCALL_LVL_DEVICE);

    device_debug();

    irq_arch_enable();

    // vfs_node_t *node;
    // vfs_open("/@DEVFS/ttyS0", O_RDWR, S_IRWXU, &node);
    // trace_debug(MODULE, "here1 node = %p", node);
    // vfs_write(node, (const void *)"Hello world    \n", 0, 16, NULL);

    // while (true)
    // {
    // }

    status_t ret = fadt_parse();
    if (ret)
    {
        trace_info(MODULE, "%s:%u\n", __FILE__, __LINE__);
        trace_info(MODULE, "func %s returning 0x%llx\n", __FUNCTION__, ret);
        goto _out;
    }

    trace_info(MODULE, "timer_now_ticks() = %lld\n", timer_now_ticks());
    trace_info(MODULE, "timer_now_ns()    = %lld\n", timer_now_ns());

    // device_debug();

    thread_t *main_thread;
    thread_create_kernel(THREAD_CALL_FUNC(kernel_main), 0, 0, &main_thread);
    // TODO: check kerrno
    sched_init(main_thread);

    trace_info(MODULE, "jump to kernel_main\n");

    schedule(NULL);

_out:

    for (;;)
    {
        ;
    }
}
