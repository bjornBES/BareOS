/*
 * File: tty_io.c
 * File Created: 28 Oct 2026
 * Author: BjornBEs
 * -----
 * Last Modified: 28 Oct 2026
 * Modified By: BjornBEs
 * -----
 */

#include "drivers/tty/tty.h"
#include "drivers/base/driver.h"

#include "drivers/base/core.h"
#include "drivers/base/class.h"

#include "vfs/filesystems/devfs/devfs.h"
#include "vfs/filesystems/devfs/devfst.h"

#include "dev/device.h"

#include "lists/list.h"

#include "vfs/inodet.h"

#include "kerrno.h"

#include "memory.h"

#include "stdio.h"

#include <array.h>

#define MODULE "tty-io"

// key_code -> uint32_t
static const wchar_t ascii[KEY_CNT] = {
    [KEY_ESC] = '\e',
    [KEY_1] = '1',
    [KEY_2] = '2',
    [KEY_3] = '3',
    [KEY_4] = '4',
    [KEY_5] = '5',
    [KEY_6] = '6',
    [KEY_7] = '7',
    [KEY_8] = '8',
    [KEY_9] = '9',
    [KEY_0] = '0',
    [KEY_MINUS] = '-',
    [KEY_EQUAL] = '=',
    [KEY_BACKSPACE] = '\b',
    [KEY_TAB] = '\t',
    [KEY_Q] = 'q',
    [KEY_W] = 'w',
    [KEY_E] = 'e',
    [KEY_R] = 'r',
    [KEY_T] = 't',
    [KEY_Y] = 'y',
    [KEY_U] = 'u',
    [KEY_I] = 'i',
    [KEY_O] = 'o',
    [KEY_P] = 'p',
    [KEY_LEFTBRACE] = '[',
    [KEY_RIGHTBRACE] = ']',
    [KEY_ENTER] = '\r',
    [KEY_LEFTCTRL] = 0,
    [KEY_A] = 'a',
    [KEY_S] = 's',
    [KEY_D] = 'd',
    [KEY_F] = 'f',
    [KEY_G] = 'g',
    [KEY_H] = 'h',
    [KEY_J] = 'j',
    [KEY_K] = 'k',
    [KEY_L] = 'l',
    [KEY_SEMICOLON] = ';',
    [KEY_APOSTROPHE] = '\'',
    [KEY_GRAVE] = '`',
    [KEY_LEFTSHIFT] = 0,
    [KEY_BACKSLASH] = '\\',
    [KEY_Z] = 'z',
    [KEY_X] = 'x',
    [KEY_C] = 'c',
    [KEY_V] = 'v',
    [KEY_B] = 'b',
    [KEY_N] = 'n',
    [KEY_M] = 'm',
    [KEY_COMMA] = ',',
    [KEY_DOT] = '.',
    [KEY_SLASH] = '/',
    [KEY_RIGHTSHIFT] = 0,
    [KEY_KPASTERISK] = '*',
    [KEY_LEFTALT] = 0,
    [KEY_SPACE] = ' ',
    [KEY_CAPSLOCK] = 0,
    [KEY_F1] = 0,
    [KEY_F2] = 0,
    [KEY_F3] = 0,
    [KEY_F4] = 0,
    [KEY_F5] = 0,
    [KEY_F6] = 0,
    [KEY_F7] = 0,
    [KEY_F8] = 0,
    [KEY_F9] = 0,
    [KEY_F10] = 0,
    [KEY_NUMLOCK] = 0,
    [KEY_SCROLL_LOCK] = 0,
    [KEY_KP7] = '7',
    [KEY_KP8] = '8',
    [KEY_KP9] = '9',
    [KEY_KPMINUS] = '-',
    [KEY_KP4] = '4',
    [KEY_KP5] = '5',
    [KEY_KP6] = '6',
    [KEY_KPPLUS] = '+',
    [KEY_KP1] = '1',
    [KEY_KP2] = '2',
    [KEY_KP3] = '3',
    [KEY_KP0] = '0',
    [KEY_KPDOT] = '.',
    [KEY_102ND] = '\\',
    [KEY_DELETE] = '\x7f',
};

static const wchar_t keymap_ctrl[KEY_CNT] = {
    [KEY_SLASH] = '\177',
    [KEY_A] = 0x41 - 0x40,
    [KEY_B] = 0x42 - 0x40,
    [KEY_C] = 0x43 - 0x40,
    [KEY_D] = 0x44 - 0x40,
    [KEY_E] = 0x45 - 0x40,
    [KEY_F] = 0x46 - 0x40,
    [KEY_G] = 0x47 - 0x40,
    [KEY_H] = 0x48 - 0x40,
    [KEY_I] = 0x49 - 0x40,
    [KEY_J] = 0x4A - 0x40,
    [KEY_K] = 0x4B - 0x40,
    [KEY_L] = 0x4C - 0x40,
    [KEY_M] = 0x4D - 0x40,
    [KEY_N] = 0x4E - 0x40,
    [KEY_O] = 0x4F - 0x40,
    [KEY_P] = 0x50 - 0x40,
    [KEY_Q] = 0x51 - 0x40,
    [KEY_R] = 0x52 - 0x40,
    [KEY_S] = 0x53 - 0x40,
    [KEY_T] = 0x54 - 0x40,
    [KEY_U] = 0x55 - 0x40,
    [KEY_V] = 0x56 - 0x40,
    [KEY_W] = 0x57 - 0x40,
    [KEY_X] = 0x58 - 0x40,
    [KEY_Y] = 0x59 - 0x40,
    [KEY_Z] = 0x5A - 0x40,
    [KEY_RIGHTBRACE] = 27,
    [KEY_BACKSLASH] = 28,
    [KEY_MINUS] = 31,
};

static const wchar_t keymap_shift[KEY_CNT] = {
    [KEY_ESC] = '\e',
    [KEY_1] = '!',
    [KEY_2] = '@',
    [KEY_3] = '#',
    [KEY_4] = '$',
    [KEY_5] = '%',
    [KEY_6] = '^',
    [KEY_7] = '&',
    [KEY_8] = '*',
    [KEY_9] = '(',
    [KEY_0] = ')',
    [KEY_MINUS] = '_',
    [KEY_EQUAL] = '+',
    [KEY_BACKSPACE] = '\b',
    [KEY_TAB] = '\t',
    [KEY_Q] = 'Q',
    [KEY_W] = 'W',
    [KEY_E] = 'E',
    [KEY_R] = 'R',
    [KEY_T] = 'T',
    [KEY_Y] = 'Y',
    [KEY_U] = 'U',
    [KEY_I] = 'I',
    [KEY_O] = 'O',
    [KEY_P] = 'P',
    [KEY_LEFTBRACE] = '{',
    [KEY_RIGHTBRACE] = '}',
    [KEY_ENTER] = '\r',
    [KEY_LEFTCTRL] = 0,
    [KEY_A] = 'A',
    [KEY_S] = 'S',
    [KEY_D] = 'D',
    [KEY_F] = 'F',
    [KEY_G] = 'G',
    [KEY_H] = 'H',
    [KEY_J] = 'J',
    [KEY_K] = 'K',
    [KEY_L] = 'L',
    [KEY_SEMICOLON] = ':',
    [KEY_APOSTROPHE] = '\"',
    [KEY_GRAVE] = '~',
    [KEY_LEFTSHIFT] = 0,
    [KEY_BACKSLASH] = '|',
    [KEY_Z] = 'Z',
    [KEY_X] = 'X',
    [KEY_C] = 'C',
    [KEY_V] = 'V',
    [KEY_B] = 'B',
    [KEY_N] = 'N',
    [KEY_M] = 'M',
    [KEY_COMMA] = '<',
    [KEY_DOT] = '>',
    [KEY_SLASH] = '?',
    [KEY_RIGHTSHIFT] = 0,
    [KEY_KPASTERISK] = '*',
    [KEY_LEFTALT] = 0,
    [KEY_SPACE] = ' ',
    [KEY_CAPSLOCK] = 0,
    [KEY_F1] = 0,
    [KEY_F2] = 0,
    [KEY_F3] = 0,
    [KEY_F4] = 0,
    [KEY_F5] = 0,
    [KEY_F6] = 0,
    [KEY_F7] = 0,
    [KEY_F8] = 0,
    [KEY_F9] = 0,
    [KEY_F10] = 0,
    [KEY_NUMLOCK] = 0,
    [KEY_SCROLL_LOCK] = 0,
    [KEY_KP7] = 0,
    [KEY_KP8] = 0,
    [KEY_KP9] = 0,
    [KEY_KPMINUS] = '-',
    [KEY_KP4] = 0,
    [KEY_KP5] = '5',
    [KEY_KP6] = 0,
    [KEY_KPPLUS] = '+',
    [KEY_KP1] = 0,
    [KEY_KP2] = 0,
    [KEY_KP3] = 0,
    [KEY_KP0] = 0,
    [KEY_KPDOT] = '\x7f',
    [KEY_102ND] = '|',
    [KEY_DELETE] = '\x7f',
};

#define ACTION_MAP_KEY(mod1, key_code) (uint64_t)((mod1) | ((uint64_t)key_code << 32))

typedef struct tty_action_raw
{
    uint64_t id;
    tty_action_t action;
} tty_action_raw_t;

static const tty_action_raw_t action_map[] = {
    {.id = ACTION_MAP_KEY(MOD_ALT, KEY_F1), .action = {}} // TODO
};

extern list_t tty_drivers;
extern device_t *console_dev;
extern const dev_class_t tty_class;

const char *tty_name(const tty_struct_t *tty)
{
    if (!tty)
    {
        return "NULL tty";
    }
    return tty->name;
}

const char *tty_driver_name(const tty_struct_t *tty)
{
    if (!tty || !tty->driver)
    {
        return "";
    }
    return tty->driver->name;
}

void __start_tty(tty_struct_t *tty)
{
    if (!tty->flow.stopped || tty->flow.tco_stopped)
    {
        return;
    }
    tty->flow.stopped = false;
    if (tty->ops->start)
    {
        tty->ops->start(tty);
    }
}

void start_tty(tty_struct_t *tty)
{
    ENTER_FUNC("%p", tty);
    spinlock_acquire(&tty->flow.lock);
    __start_tty(tty);
    spinlock_release(&tty->flow.lock);
}

wchar_t tty_layout_resolve(key_code_t key, key_modifiers_t mods)
{
    ENTER_FUNC("0x%x, 0x%x", key, mods);
    if ((mods & (MOD_CTRL | MOD_SHIFT | MOD_ALT)) == (MOD_CTRL | MOD_SHIFT | MOD_ALT))
    {
        FUNC_NOT_IMPLEMENTED();
    }
    else if ((mods & (MOD_CTRL | MOD_SHIFT)) == (MOD_CTRL | MOD_SHIFT))
    {
        FUNC_NOT_IMPLEMENTED();
    }
    else if ((mods & (MOD_CTRL | MOD_ALT)) == (MOD_CTRL | MOD_ALT))
    {
        FUNC_NOT_IMPLEMENTED();
    }
    else if ((mods & (MOD_SHIFT | MOD_ALT)) == (MOD_SHIFT | MOD_ALT))
    {
        FUNC_NOT_IMPLEMENTED();
    }
    else if (mods & MOD_ALT)
    {
        FUNC_NOT_IMPLEMENTED();
    }
    else if (mods & MOD_CTRL)
    {
        return keymap_ctrl[key];
    }
    else if (mods & MOD_SHIFT || mods & MOD_CAPS)
    {
        return keymap_shift[key];
    }
    return ascii[key];
}

status_t tty_process_key_event(key_event_t *ev, wchar_t *char_out, tty_action_t **action_out)
{
    *action_out = NULL;
    // drop key-up events for non-modifiers
    if (ev->action == KEY_RELEASED)
    {
        return KERRNO_UNSUCCESS;
    }

    if (!char_out || !action_out)
    {
        KERRNO_RETURN(KERRNO_BAD_VALUE, "\n");
    }

    uint64_t action_id = ACTION_MAP_KEY(ev->mods, ev->key);

    for (size_t i = 0; i < ARRAY_SIZE(action_map); i++)
    {
        tty_action_raw_t raw = action_map[i];
        if (raw.id == action_id)
        {
            // trace_debug(MODULE, "raw.id 0x%llx == id 0x%llx\n", raw.id, action_id);
            *action_out = &raw.action;
            return KERRNO_SUCCESS;
        }
    }

    *char_out = tty_layout_resolve(ev->key, ev->mods);
    return KERRNO_SUCCESS;
}

status_t tty_receive_key(tty_struct_t *tty, key_event_t *ev, device_id_t dev_id)
{
    ENTER_FUNC("%p, %p, %p", tty, ev, dev_id.device);
    if (ev->action == KEY_RELEASED)
    {
        return KERRNO_SUCCESS;
    }
    wchar_t ch = 0;
    tty_action_t *action = NULL;
    bool is_action = false;
    tty_process_key_event(ev, &ch, &action);
    if (action != NULL)
    {
        FUNC_NOT_IMPLEMENTED();
        // TODO:
        return KERRNO_SUCCESS;
    }
    return tty_receive(tty, ch);
}

status_t tty_echo(tty_struct_t *tty, char c)
{
    FUNC_NOT_IMPLEMENTED();
    return KERRNO_UNSUCCESS;
}

status_t tty_echo_erase(tty_struct_t *tty)
{
    FUNC_NOT_IMPLEMENTED();
    return KERRNO_UNSUCCESS;
}

status_t tty_receive(tty_struct_t *tty, wchar_t ch)
{
    return tty->ldisc->ops->ldisc_receive(tty, ch);
}

status_t tty_read(tty_struct_t *tty, uint8_t *ch, size_t count, ssize_t *out_size)
{
    ENTER_FUNC("%p, %p, %u, %p", tty, ch, count, out_size);
    ssize_t size;
    status_t ret = tty->ldisc->ops->ldisc_read(tty, NULL, ch, count, &size);
    if (out_size)
    {
        *out_size = size;
    }
    return ret;
}

status_t tty_write(tty_struct_t *tty, const uint8_t *ch, size_t count, ssize_t *out_size)
{
    ENTER_FUNC("%p, %p, %u, %p", tty, ch, count, out_size);
    // trace_debug(MODULE, "tty tty_dev = %p", tty->tty_dev);
    // trace_debug(MODULE, "tty dev = %p", &tty->tty_dev->dev);
    ssize_t size;
    status_t ret = tty->ldisc->ops->ldisc_write(tty, NULL, ch, count, &size);
    if (out_size)
    {
        *out_size = size;
    }
    return ret;
}

status_t tty_dev_write(device_t *dev, const void *buf, size_t len, off_t off, ssize_t *size_out)
{
    ENTER_FUNC("%p, %p, 0x%x, 0x%x, %p", dev, buf, len, off, size_out);
    tty_dev_t *tty_dev = to_tty_dev(dev);
    // trace_debug(MODULE, "tty_dev tty = %p", tty_dev->tty);
    // trace_debug(MODULE, "tty_dev dev = %p", &tty_dev->dev);
    uint8_t *buffer = (void *)buf;
    return tty_write(tty_dev->tty, buffer, len, size_out);
}

status_t tty_put_char(tty_struct_t *tty, uint8_t ch)
{
    if (tty->ops->put_char)
    {
        return tty->ops->put_char(tty, ch);
    }
    ssize_t count = 0;
    status_t ret = tty->ops->tty_write(tty, &ch, 1, &count);
    if (count != 1)
    {
        KERRNO_RETURN(KERRNO_UNSUCCESS, "\n");
    }
    return ret;
}

status_t tty_write_room(tty_struct_t *tty, size_t *out_size)
{
    if (tty->ops->write_room)
    {
        if (!out_size)
        {
            KERRNO_RETURN(KERRNO_BAD_VALUE, "out_size is null\n");
        }
        return tty->ops->write_room(tty, out_size);
    }
    *out_size = 2048;
    return KERRNO_SUCCESS;
}

status_t tty_do_resize(tty_struct_t *tty, winsize_t *ws)
{
    // FUNC_NOT_IMPLEMENTED();
    tty->winsize = *ws;
    return KERRNO_SUCCESS;
}

INTERNAL ssize_t tty_line_name(tty_driver_t *driver, int index, char *p)
{
    if (driver->flags & TTY_DRIVER_UNNUMBERED_NODE)
    {
        return snprintf(p, DEVICE_NAME_MAX, "%s", driver->name);
    }
    else
    {
        return snprintf(p, DEVICE_NAME_MAX, "%s%d", driver->name, index + driver->name_base);
    }
}

device_id_t tty_devnum(tty_struct_t *tty)
{
    return (device_id_t) {.major = tty->driver->major, .device = tty->driver->device, .minor = tty->driver->minor_start + tty->index};
}

INTERNAL device_t *tty_get_device(tty_struct_t *tty)
{
    device_id_t devt = tty_devnum(tty);

    device_t *dev;
    status_t ret = class_find_device_by_devt(&tty_class, devt.id, &dev);
    if (ret)
    {
        return NULL;
    }
    return dev;
}

status_t alloc_tty_struct(tty_driver_t *driver, int idx, tty_struct_t **out_tty)
{
    ENTER_FUNC("%p, %u, %p", driver, idx, out_tty);
    tty_struct_t *tty;

    tty = kzmalloc(sizeof(tty_struct_t));
    if (!tty)
    {
        KERRNO_RETURN(KERRNO_ALLOC_FAILED, "\n");
    }

    if (tty_ldisc_init(tty))
    {
        return kfree(tty);
    }

    tty->driver = driver;
    tty->ops = driver->ops;
    tty->index = idx;
    tty_line_name(driver, idx, tty->name);
    device_t *dev = tty_get_device(tty);
    trace_info(MODULE, "device: %u (%p), id:0x%x, dev_id=%u:%u:%u, %s(%u), name:\"%s\", driver:%p, parent: %p\n", 0, dev, dev->id, dev->devt.major, dev->devt.device, dev->devt.minor, dev->class->name, dev->class->type, dev->name, dev->driver, dev->parent);
    tty->tty_dev = to_tty_dev(dev);
    *out_tty = tty;

    return KERRNO_SUCCESS;
}

status_t tty_register_device_attr(tty_driver_t *driver, uint32_t index, device_t *parent, void *drvdata, tty_dev_t **dev_out)
{
    ENTER_FUNC("%p, %u, %p, %p, %p", driver, index, parent, drvdata, dev_out);
    status_t ret;
    device_info_t info;

    if (index >= driver->num)
    {
        KERRNO_RETURN(KERRNO_BAD_ARGUMENT, "%s: Attempt to register invalid tty line number (%d)\n", driver->name, index);
    }

    tty_dev_t *tty_dev = kzmalloc(sizeof(tty_dev_t));
    if (!tty_dev)
    {
        // TODO
        KERRNO_RETURN(KERRNO_ALLOC_FAILED, "\n");
    }
    device_t *dev = &tty_dev->dev;

    if (driver->type == TTY_DRIVER_TYPE_PTY)
    {
        FUNC_NOT_IMPLEMENTED();
        // pty_line_name(driver, index, name);
    }
    else
    {
        tty_line_name(driver, index, dev->name);
    }
    info.init_name = "\0";

    info.dev_id.major = driver->major;
    info.dev_id.device = driver->device;
    info.dev_id.minor = driver->minor_start + index;

    dev->class = &tty_class;
    // dev->ops.release = tty_device_create_release;
    device_set_drvdata(dev, drvdata);
    info.driver = &driver->driver;

    if (parent)
    {
        memcpy(&dev->ops, &parent->ops, sizeof(device_ops_t));
        info.parent = parent;
    }
    else
    {
    }

    ret = device_register_id(dev, &info);
    if (ret)
    {
        goto err_del;
    }

    ret = devfs_add(&tty_dev->dev);
    if (ret)
    {
        goto err_put;
    }

    *dev_out = tty_dev;
    return KERRNO_SUCCESS;

err_put:
    device_put(dev);
err_del:
    kfree(dev);

    LOG_RETURN(ret);
}

status_t tty_register_device(tty_driver_t *driver, uint32_t index, device_t *parent, tty_dev_t **out_dev)
{
    return tty_register_device_attr(driver, index, parent, NULL, out_dev);
}

status_t tty_unregister_device(tty_driver_t *tty_driver, unsigned index)
{
    // device_destroy(&tty_class, MKDEV(tty_driver->major, tty_driver->minor_start) + index);
    FUNC_NOT_IMPLEMENTED();
    return KERRNO_SUCCESS;
}

void tty_init_termios(tty_struct_t *tty)
{
    int idx = tty->index;

    if (tty->driver->flags & TTY_DRIVER_RESET_TERMIOS)
    {
        tty->termios = tty->driver->init_termios;
    }
    else
    {
        termios_t *tp = tty->driver->termios[idx];
        if (tp != NULL)
        {
            tty->termios = *tp;
            tty->termios.c_line = tty->driver->init_termios.c_line;
        }
        else
        {
            tty->termios = tty->driver->init_termios;
        }
    }
    // tty->termios.c_ispeed = tty_termios_input_baud_rate(&tty->termios);
    // tty->termios.c_ospeed = tty_termios_baud_rate(&tty->termios);
}

status_t tty_standard_install(tty_driver_t *driver, tty_struct_t *tty)
{
    tty_init_termios(tty);
    // tty_driver_kref_get(driver);
    // tty->count++;
    driver->ttys[tty->index] = tty;
    return KERRNO_SUCCESS;
}

status_t tty_init_dev(tty_driver_t *driver, int idx, device_t *parent, tty_struct_t **tty_out, tty_dev_t **dev_out)
{
    ENTER_FUNC("%p, %u, %p, %p", driver, idx, tty_out, dev_out);
    tty_struct_t *tty;
    status_t ret;

    tty_dev_t *tty_dev;
    ret = tty_register_device(driver, idx, parent, &tty_dev);
    if (ret)
    {
        return ret;
    }
    *dev_out = tty_dev;

    ret = alloc_tty_struct(driver, idx, &tty);
    if (ret)
    {
        return ret;
    }
    tty->tty_dev = tty_dev;

    ret = tty_standard_install(driver, tty);
    if (ret)
    {
        return ret;
    }
    if (driver->ops->tty_install)
    {
        ret = driver->ops->tty_install(driver, tty);
        if (ret)
        {
            return ret;
        }
    }

    ret = tty_ldisc_setup(tty, tty->link);

    *tty_out = tty;

    tty_dev->tty = tty;
    tty->tty_dev = tty_dev;
    return KERRNO_SUCCESS;
}

status_t tty_register_driver(tty_driver_t *tty_driver, tty_dev_t **out_tty_dev)
{
    ENTER_FUNC("%p", tty_driver);
    device_info_t info = {
        .dev_id = {
            .major = tty_driver->major,
            .device = tty_driver->device,
            .minor = 0,
        },
        .init_name = "\0",
    };
    tty_dev_t *tty_dev = core_device_create_type(&tty_class, &info, tty_dev_t, NULL, tty_driver->name);
    // tty_driver->device = tty_dev->dev.devt.device;
    // tty_driver->minor_start = tty_dev->dev.devt.minor + 1;
    // return driver_register(&tty_driver->driver);

    tty_dev->dev.ops.write = tty_dev_write;

    tty_dev->dev.driver = &tty_driver->driver;
    tty_dev->driver = tty_driver;
    devfs_add(&tty_dev->dev);

    status_t ret = 0;

    ADD_THIS_TO_LIST(tty_drivers, tty_driver);

    int i = 0;

    if (!(tty_driver->flags & TTY_DRIVER_DYNAMIC_DEV))
    {
        for (i = 0; i < tty_driver->num; i++)
        {
            tty_dev_t *t_dev;
            tty_struct_t *tty;
            ret = tty_init_dev(tty_driver, i, &tty_dev->dev, &tty, &t_dev);
            KERRNO_CHECK_RETURN(ret);
            if (ret)
            {
                goto err_unreg_devs;
            }
            tty_driver->ttys[i] = tty;
            if (!active_tty)
            {
                active_tty = tty;
            }
        }
    }
    tty_driver->flags |= TTY_DRIVER_INSTALLED;

    if (!console_dev->drv_data)
    {
        device_set_drvdata(console_dev, (void *)tty_dev->dev.devt.id);
    }
    if (out_tty_dev)
    {
        *out_tty_dev = tty_dev;
    }

    return KERRNO_SUCCESS;

err_unreg_devs:
    for (i--; i >= 0; i--)
    {
        tty_unregister_device(tty_driver, i);
    }

    list_remove(&tty_drivers, &THIS_NODE(tty_driver));

    // err_unreg_char:
    device_unregister(&tty_dev->dev);
    // err:
    return ret;
}

status_t tty_alloc_driver(uint32_t lines, tty_driver_flag_t flags, tty_driver_t **out)
{
    tty_driver_t *driver;
    status_t ret;

    if (!lines || (flags & TTY_DRIVER_UNNUMBERED_NODE && lines > 1))
    {
        KERRNO_RETURN(KERRNO_BAD_ARGUMENT, "\n"); // TODO
    }

    driver = kzmalloc(sizeof(tty_driver_t));
    if (!driver)
    {
        KERRNO_RETURN(KERRNO_ALLOC_FAILED, "no more memory\n");
    }

    driver->num = lines;
    driver->flags = flags;

    if (!(flags & TTY_DRIVER_DEVPTS_MEM))
    {
        driver->ttys = kcalloc(lines, sizeof(tty_struct_t *));
        driver->termios = kcalloc(lines, sizeof(termios_t));
        if (!driver->ttys || !driver->termios)
        {
            KERRNO_NO_RETURN(KERRNO_ALLOC_FAILED, "");
            ret = KERRNO_ALLOC_FAILED;
            goto err_free_all;
        }
    }

    if (!(flags & TTY_DRIVER_DYNAMIC_ALLOC))
    {
        // driver->ports = kzalloc_objs(*driver->ports, lines);
        // if (!driver->ports)
        // {
        //     err = -KERRNO_ALLOC_FAILED;
        //     goto err_free_all;
        // }
    }

    // driver->cdevs = kzalloc_objs(*driver->cdevs, cdevs);
    // if (!driver->cdevs)
    // {
    //     err = -KERRNO_ALLOC_FAILED;
    //     goto err_free_all;
    // }

    *out = driver;
    return KERRNO_SUCCESS;
err_free_all:
    // kfree(driver->ports);
    kfree(driver->ttys);
    kfree(driver->termios);
    // kfree(driver->cdevs);
    kfree(driver);
    return ret;
}

status_t tty_do_open(tty_struct_t *tty, vfs_node_t *out_file)
{
    ENTER_FUNC("%p, %p", tty, out_file);

    status_t ret = 0;
    tty_driver_t *tty_driver = tty->driver;
    trace_info(MODULE, "tty_driver->major = %u, tty_driver->device = %u, tty_driver->minor_start = %u, tty_driver->name_base = %u, tty_driver->num = %u\n", tty_driver->major, tty_driver->device, tty_driver->minor_start, tty_driver->name_base, tty_driver->num);

    if (tty->ops->tty_open)
    {
        ret = tty->ops->tty_open(tty, out_file);
        KERRNO_CHECK_RETURN(ret);
    }
    else
    {
        KERRNO_RETURN(KERRNO_BAD_VALUE, "\n"); // TODO
    }

    return KERRNO_SUCCESS;
}

status_t tty_open(inode_t *inode, vfs_node_t *out_file)
{
    ENTER_FUNC("%p, %p", inode, out_file);
    dev_inode_t *dev_inode = to_dev_inode(inode);
    device_t *dev;
    status_t ret = device_get_device(&dev_inode->dev_id, &dev);
    KERRNO_CHECK_RETURN(ret);

    trace_info(MODULE, "device: %u (%p), id:0x%x, dev_id=%u:%u:%u, %s(%u), name:%s, driver:%p, parent: %p\n", 0, dev, dev->id, dev->devt.major, dev->devt.device, dev->devt.minor, dev->class->name, dev->class->type, dev->name, dev->driver, dev->parent);

    tty_dev_t *tty_dev = to_tty_dev(dev);
    return tty_do_open(tty_dev->tty, out_file);
}
