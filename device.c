/**
 * device.c - Device Driver Framework
 * 
 * Provides abstraction layer for hardware devices
 */

#include "kernel.h"
#include <string.h>

/* Device registry */
static device_t devices[MAX_DEVICES];

/* ============================================================================
 * DEVICE REGISTRATION
 * ============================================================================ */

device_t* device_register(const char *name, device_type_t type, const device_ops_t *ops) {
    if (name == NULL || ops == NULL) {
        return NULL;
    }
    
    enter_critical();
    
    /* Find free device slot */
    device_t *dev = NULL;
    for (int i = 0; i < MAX_DEVICES; i++) {
        if (!devices[i].is_allocated) {
            dev = &devices[i];
            break;
        }
    }
    
    if (dev == NULL) {
        exit_critical();
        return NULL;
    }
    
    /* Initialize device */
    dev->type = type;
    dev->ops = ops;
    dev->driver_data = NULL;
    dev->is_open = false;
    dev->is_allocated = true;
    strncpy(dev->name, name, sizeof(dev->name) - 1);
    dev->name[sizeof(dev->name) - 1] = '\0';
    
    /* Create device mutex */
    dev->dev_mutex = mutex_create(name);
    if (dev->dev_mutex == NULL) {
        dev->is_allocated = false;
        exit_critical();
        return NULL;
    }
    
    exit_critical();
    return dev;
}

int device_unregister(device_t *dev) {
    if (dev == NULL || !dev->is_allocated) {
        return -1;
    }
    
    enter_critical();
    
    /* Close device if open */
    if (dev->is_open) {
        device_close(dev);
    }
    
    /* Delete mutex */
    if (dev->dev_mutex != NULL) {
        mutex_delete(dev->dev_mutex);
    }
    
    dev->is_allocated = false;
    
    exit_critical();
    return 0;
}

device_t* device_get(const char *name) {
    if (name == NULL) {
        return NULL;
    }
    
    enter_critical();
    
    for (int i = 0; i < MAX_DEVICES; i++) {
        if (devices[i].is_allocated && strcmp(devices[i].name, name) == 0) {
            exit_critical();
            return &devices[i];
        }
    }
    
    exit_critical();
    return NULL;
}

/* ============================================================================
 * DEVICE OPERATIONS
 * ============================================================================ */

int device_open(device_t *dev) {
    if (dev == NULL || !dev->is_allocated) {
        return -1;
    }
    
    if (mutex_lock(dev->dev_mutex, TIMEOUT_INFINITE) != 0) {
        return -1;
    }
    
    int result = -1;
    
    if (!dev->is_open) {
        if (dev->ops->open != NULL) {
            result = dev->ops->open(dev);
            if (result == 0) {
                dev->is_open = true;
            }
        } else {
            dev->is_open = true;
            result = 0;
        }
    }
    
    mutex_unlock(dev->dev_mutex);
    return result;
}

int device_close(device_t *dev) {
    if (dev == NULL || !dev->is_allocated) {
        return -1;
    }
    
    if (mutex_lock(dev->dev_mutex, TIMEOUT_INFINITE) != 0) {
        return -1;
    }
    
    int result = 0;
    
    if (dev->is_open) {
        if (dev->ops->close != NULL) {
            result = dev->ops->close(dev);
        }
        dev->is_open = false;
    }
    
    mutex_unlock(dev->dev_mutex);
    return result;
}

int device_read(device_t *dev, void *buf, uint32_t size) {
    if (dev == NULL || !dev->is_allocated || !dev->is_open || buf == NULL) {
        return -1;
    }
    
    if (dev->ops->read == NULL) {
        return -1;  // Operation not supported
    }
    
    if (mutex_lock(dev->dev_mutex, TIMEOUT_INFINITE) != 0) {
        return -1;
    }
    
    int result = dev->ops->read(dev, buf, size);
    
    mutex_unlock(dev->dev_mutex);
    return result;
}

int device_write(device_t *dev, const void *buf, uint32_t size) {
    if (dev == NULL || !dev->is_allocated || !dev->is_open || buf == NULL) {
        return -1;
    }
    
    if (dev->ops->write == NULL) {
        return -1;  // Operation not supported
    }
    
    if (mutex_lock(dev->dev_mutex, TIMEOUT_INFINITE) != 0) {
        return -1;
    }
    
    int result = dev->ops->write(dev, buf, size);
    
    mutex_unlock(dev->dev_mutex);
    return result;
}

int device_ioctl(device_t *dev, uint32_t cmd, void *arg) {
    if (dev == NULL || !dev->is_allocated || !dev->is_open) {
        return -1;
    }
    
    if (dev->ops->ioctl == NULL) {
        return -1;  // Operation not supported
    }
    
    if (mutex_lock(dev->dev_mutex, TIMEOUT_INFINITE) != 0) {
        return -1;
    }
    
    int result = dev->ops->ioctl(dev, cmd, arg);
    
    mutex_unlock(dev->dev_mutex);
    return result;
}

/* ============================================================================
 * EXAMPLE DEVICE DRIVERS
 * ============================================================================ */

/* Virtual Serial Device Driver */
typedef struct {
    char tx_buffer[256];
    uint32_t tx_head;
    uint32_t tx_tail;
    char rx_buffer[256];
    uint32_t rx_head;
    uint32_t rx_tail;
} serial_driver_data_t;

static serial_driver_data_t serial_data = {0};

static int serial_open(device_t *dev) {
    dev->driver_data = &serial_data;
    serial_data.tx_head = 0;
    serial_data.tx_tail = 0;
    serial_data.rx_head = 0;
    serial_data.rx_tail = 0;
    return 0;
}

static int serial_close(device_t *dev) {
    (void)dev;
    return 0;
}

static int serial_write(device_t *dev, const void *buf, uint32_t size) {
    serial_driver_data_t *data = (serial_driver_data_t *)dev->driver_data;
    const char *str = (const char *)buf;
    
    for (uint32_t i = 0; i < size; i++) {
        data->tx_buffer[data->tx_tail] = str[i];
        data->tx_tail = (data->tx_tail + 1) % sizeof(data->tx_buffer);
    }
    
    return size;
}

static int serial_read(device_t *dev, void *buf, uint32_t size) {
    serial_driver_data_t *data = (serial_driver_data_t *)dev->driver_data;
    char *dest = (char *)buf;
    uint32_t count = 0;
    
    while (count < size && data->rx_head != data->rx_tail) {
        dest[count++] = data->rx_buffer[data->rx_head];
        data->rx_head = (data->rx_head + 1) % sizeof(data->rx_buffer);
    }
    
    return count;
}

static const device_ops_t serial_ops = {
    .open = serial_open,
    .close = serial_close,
    .read = serial_read,
    .write = serial_write,
    .ioctl = NULL
};

/* Register virtual serial device */
device_t* serial_device_init(void) {
    return device_register("serial0", DEVICE_TYPE_SERIAL, &serial_ops);
}
