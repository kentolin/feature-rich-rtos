/**
 * main.c - Feature-Rich RTOS Demo Application
 * 
 * Comprehensive demonstration of all RTOS features:
 * - Software Timers
 * - Memory Pools
 * - Device Drivers
 * - Work Queues
 * - Mailboxes
 * - Power Management
 * - Shell/CLI
 */

#include "kernel.h"
#include <stdio.h>

/* GPIO and LED definitions */
#define GPIOD_BASE          0x40020C00
#define RCC_AHB1ENR         (*(volatile uint32_t *)0x40023830)
#define LED_GREEN           (1 << 12)
#define LED_ORANGE          (1 << 13)
#define LED_RED             (1 << 14)
#define LED_BLUE            (1 << 15)

typedef struct {
    volatile uint32_t MODER;
    volatile uint32_t OTYPER;
    volatile uint32_t OSPEEDR;
    volatile uint32_t PUPDR;
    volatile uint32_t IDR;
    volatile uint32_t ODR;
    volatile uint32_t BSRR;
    volatile uint32_t LCKR;
    volatile uint32_t AFR[2];
} GPIO_TypeDef;

#define GPIOD ((GPIO_TypeDef *)GPIOD_BASE)

/* ============================================================================
 * GLOBAL RESOURCES
 * ============================================================================ */

static memory_pool_t *sensor_data_pool;
static workqueue_t *data_processing_wq;
static mailbox_t *command_mailbox;
static device_t *serial_device;
static timer_t *heartbeat_timer;
static timer_t *stats_timer;
static event_group_t *system_events;

#define EVENT_SYSTEM_INIT       (1 << 0)
#define EVENT_SENSORS_READY     (1 << 1)
#define EVENT_NETWORK_UP        (1 << 2)

/* Sensor data structure */
typedef struct {
    uint32_t sensor_id;
    uint32_t timestamp;
    float temperature;
    float humidity;
    float pressure;
} sensor_data_t;

/* ============================================================================
 * GPIO FUNCTIONS
 * ============================================================================ */

static void gpio_init(void) {
    RCC_AHB1ENR |= (1 << 3);
    GPIOD->MODER &= ~0xFF000000;
    GPIOD->MODER |= 0x55000000;
    GPIOD->OTYPER &= ~(LED_GREEN | LED_ORANGE | LED_RED | LED_BLUE);
    GPIOD->OSPEEDR &= ~0xFF000000;
    GPIOD->OSPEEDR |= 0x55000000;
    GPIOD->PUPDR &= ~0xFF000000;
    GPIOD->ODR &= ~(LED_GREEN | LED_ORANGE | LED_RED | LED_BLUE);
}

static void led_toggle(uint32_t led) {
    GPIOD->ODR ^= led;
}

/* ============================================================================
 * SOFTWARE TIMER CALLBACKS
 * ============================================================================ */

void heartbeat_callback(void *param) {
    (void)param;
    led_toggle(LED_GREEN);
}

void stats_callback(void *param) {
    (void)param;
    
    system_stats_t stats;
    kernel_get_stats(&stats);
    
    /* Would print stats in real system */
    led_toggle(LED_BLUE);
}

/* ============================================================================
 * SENSOR SIMULATION TASK
 * ============================================================================ */

void sensor_task(void *param) {
    (void)param;
    uint32_t reading_count = 0;
    
    /* Wait for system initialization */
    event_wait(system_events, EVENT_SYSTEM_INIT, 0, TIMEOUT_INFINITE);
    
    /* Signal sensors ready */
    task_delay(100);
    event_set(system_events, EVENT_SENSORS_READY);
    
    while (1) {
        /* Allocate sensor data from pool */
        sensor_data_t *data = (sensor_data_t *)mempool_alloc(sensor_data_pool, 1000);
        
        if (data != NULL) {
            /* Read sensors (simulated) */
            data->sensor_id = 1;
            data->timestamp = get_tick_count();
            data->temperature = 25.0f + (reading_count % 10);
            data->humidity = 60.0f + (reading_count % 20);
            data->pressure = 1013.25f + (reading_count % 5);
            
            /* Send to processing via mailbox */
            if (mailbox_send(command_mailbox, data, 100) != 0) {
                /* Failed to send, free memory */
                mempool_free(sensor_data_pool, data);
            }
            
            reading_count++;
            led_toggle(LED_ORANGE);
        }
        
        task_delay(500);  // Read sensors every 500ms
    }
}

/* ============================================================================
 * DATA PROCESSING WORK FUNCTION
 * ============================================================================ */

void process_sensor_data_work(void *param) {
    sensor_data_t *data = (sensor_data_t *)param;
    
    if (data != NULL) {
        /* Process data (simulated) */
        /* In real system: filter, analyze, store, transmit */
        
        /* Free memory back to pool */
        mempool_free(sensor_data_pool, data);
        
        led_toggle(LED_RED);
    }
}

/* ============================================================================
 * DATA PROCESSOR TASK
 * ============================================================================ */

void data_processor_task(void *param) {
    (void)param;
    
    /* Wait for system initialization */
    event_wait(system_events, EVENT_SYSTEM_INIT | EVENT_SENSORS_READY, 
               EVENT_WAIT_ALL, TIMEOUT_INFINITE);
    
    while (1) {
        /* Receive sensor data from mailbox */
        sensor_data_t *data = NULL;
        
        if (mailbox_receive(command_mailbox, (void **)&data, 1000) == 0) {
            /* Submit work to workqueue for processing */
            workqueue_submit(data_processing_wq, process_sensor_data_work, data);
        }
        
        task_delay(10);
    }
}

/* ============================================================================
 * DEVICE DRIVER DEMO TASK
 * ============================================================================ */

void device_demo_task(void *param) {
    (void)param;
    
    /* Wait for system initialization */
    event_wait(system_events, EVENT_SYSTEM_INIT, 0, TIMEOUT_INFINITE);
    
    /* Open serial device */
    if (device_open(serial_device) == 0) {
        while (1) {
            /* Write to device */
            const char *msg = "Feature-Rich RTOS Running!\n";
            device_write(serial_device, msg, strlen(msg));
            
            task_delay(5000);  // Every 5 seconds
        }
    }
}

/* ============================================================================
 * POWER MANAGEMENT TASK
 * ============================================================================ */

void power_management_task(void *param) {
    (void)param;
    
    /* Wait for system initialization */
    event_wait(system_events, EVENT_SYSTEM_INIT, 0, TIMEOUT_INFINITE);
    
    while (1) {
        /* Check system load */
        system_stats_t stats;
        kernel_get_stats(&stats);
        
        /* Adjust power state based on CPU usage */
        if (stats.cpu_usage_percent < 10) {
            /* Low load - can sleep */
            power_set_state(POWER_STATE_IDLE);
        } else if (stats.cpu_usage_percent < 50) {
            /* Medium load - normal operation */
            power_set_state(POWER_STATE_ACTIVE);
        } else {
            /* High load - boost performance */
            power_set_state(POWER_STATE_ACTIVE);
        }
        
        task_delay(1000);  // Check every second
    }
}

/* ============================================================================
 * COMMUNICATION TASK (Simulated Network)
 * ============================================================================ */

void communication_task(void *param) {
    (void)param;
    
    /* Wait for system initialization */
    event_wait(system_events, EVENT_SYSTEM_INIT, 0, TIMEOUT_INFINITE);
    
    /* Simulate network startup */
    task_delay(2000);
    event_set(system_events, EVENT_NETWORK_UP);
    
    while (1) {
        /* Simulated network activity */
        task_delay(3000);
    }
}

/* ============================================================================
 * INITIALIZATION TASK
 * ============================================================================ */

void init_task(void *param) {
    (void)param;
    
    printf("\n========================================\n");
    printf("Feature-Rich RTOS Starting...\n");
    printf("========================================\n");
    
    /* Initialize GPIO */
    gpio_init();
    
    /* Flash all LEDs as startup indicator */
    GPIOD->ODR |= (LED_GREEN | LED_ORANGE | LED_RED | LED_BLUE);
    task_delay(500);
    GPIOD->ODR &= ~(LED_GREEN | LED_ORANGE | LED_RED | LED_BLUE);
    task_delay(200);
    
    /* Create event group */
    system_events = event_create("system_events");
    
    /* Create memory pool for sensor data */
    sensor_data_pool = mempool_create(sizeof(sensor_data_t), 16, "sensor_pool");
    printf("✓ Memory pool created: 16 blocks of %u bytes\n", sizeof(sensor_data_t));
    
    /* Create work queue */
    data_processing_wq = workqueue_create("data_wq", 4);
    printf("✓ Work queue created\n");
    
    /* Create mailbox */
    command_mailbox = mailbox_create(32, "cmd_mbox");
    printf("✓ Mailbox created: 32 message capacity\n");
    
    /* Register and open serial device */
    extern device_t* serial_device_init(void);
    serial_device = serial_device_init();
    printf("✓ Serial device registered\n");
    
    /* Create software timers */
    heartbeat_timer = timer_create("heartbeat", 500, TIMER_PERIODIC, 
                                   heartbeat_callback, NULL);
    timer_start(heartbeat_timer);
    printf("✓ Heartbeat timer started (500ms)\n");
    
    stats_timer = timer_create("stats", 2000, TIMER_PERIODIC, 
                               stats_callback, NULL);
    timer_start(stats_timer);
    printf("✓ Statistics timer started (2s)\n");
    
    /* Initialize shell commands */
    extern void shell_init_commands(void);
    shell_init_commands();
    printf("✓ Shell commands registered\n");
    
    /* Create application tasks */
    task_create(sensor_task, NULL, 2, STACK_SIZE, "sensor");
    task_create(data_processor_task, NULL, 3, STACK_SIZE, "processor");
    task_create(device_demo_task, NULL, 5, STACK_SIZE, "device");
    task_create(power_management_task, NULL, 6, STACK_SIZE, "power");
    task_create(communication_task, NULL, 4, STACK_SIZE, "comm");
    task_create(shell_task, NULL, 7, STACK_SIZE, "shell");
    printf("✓ Application tasks created\n");
    
    printf("\n========================================\n");
    printf("System Features Enabled:\n");
    printf("  ✓ Software Timers\n");
    printf("  ✓ Memory Pools\n");
    printf("  ✓ Device Drivers\n");
    printf("  ✓ Work Queues\n");
    printf("  ✓ Mailboxes\n");
    printf("  ✓ Power Management\n");
    printf("  ✓ Shell/CLI\n");
    printf("========================================\n");
    
    /* Signal system initialization complete */
    event_set(system_events, EVENT_SYSTEM_INIT);
    
    /* Delete initialization task */
    task_delete(NULL);
}

/* ============================================================================
 * MAIN FUNCTION
 * ============================================================================ */

int main(void) {
    /* Initialize kernel */
    kernel_init();
    
    /* Create initialization task */
    task_create(init_task, NULL, 0, STACK_SIZE, "init");
    
    /* Start scheduler - never returns */
    kernel_start();
    
    return 0;
}

/* ============================================================================
 * EXCEPTION HANDLERS
 * ============================================================================ */

void HardFault_Handler(void) {
    GPIOD->ODR |= (LED_GREEN | LED_ORANGE | LED_RED | LED_BLUE);
    while (1);
}

void NMI_Handler(void) {
    while (1);
}

void MemManage_Handler(void) {
    while (1);
}

void BusFault_Handler(void) {
    while (1);
}

void UsageFault_Handler(void) {
    while (1);
}
