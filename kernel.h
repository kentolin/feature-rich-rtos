/**
 * kernel.h - Feature-Rich RTOS API Definitions
 * 
 * Enterprise-grade RTOS with complete feature set
 * Target: ARM Cortex-M4
 */

#ifndef KERNEL_H
#define KERNEL_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/* Configuration */
#define MAX_TASKS           32      // Maximum number of tasks
#define STACK_SIZE          512     // Stack size per task (in words, 2KB)
#define SYSTICK_FREQ_HZ     1000    // System tick frequency (1ms)
#define MAX_SEMAPHORES      32      // Maximum number of semaphores
#define MAX_MUTEXES         32      // Maximum number of mutexes
#define MAX_QUEUES          16      // Maximum number of message queues
#define MAX_EVENT_GROUPS    16      // Maximum number of event groups
#define MAX_TIMERS          32      // Maximum number of software timers
#define MAX_MEMORY_POOLS    16      // Maximum number of memory pools
#define MAX_DEVICES         32      // Maximum number of devices
#define MAX_WORKQUEUES      8       // Maximum number of work queues
#define MAX_MAILBOXES       16      // Maximum number of mailboxes

/* Enable/Disable features */
#define FEATURE_TIMERS          1   // Software timers
#define FEATURE_MEMORY_POOLS    1   // Dynamic memory pools
#define FEATURE_DEVICES         1   // Device driver framework
#define FEATURE_POWER_MGMT      1   // Power management
#define FEATURE_SHELL           1   // Command line interface
#define FEATURE_STATISTICS      1   // Advanced statistics
#define FEATURE_WORKQUEUES      1   // Deferred work processing

/* Task States */
typedef enum {
    TASK_STATE_READY = 0,
    TASK_STATE_RUNNING,
    TASK_STATE_BLOCKED,
    TASK_STATE_SUSPENDED,
    TASK_STATE_DELETED
} task_state_t;

/* Task blocked reasons */
typedef enum {
    BLOCKED_NONE = 0,
    BLOCKED_DELAY,
    BLOCKED_SEMAPHORE,
    BLOCKED_MUTEX,
    BLOCKED_QUEUE_SEND,
    BLOCKED_QUEUE_RECEIVE,
    BLOCKED_EVENT,
    BLOCKED_MAILBOX_SEND,
    BLOCKED_MAILBOX_RECEIVE
} blocked_reason_t;

/* Timer types */
typedef enum {
    TIMER_ONE_SHOT = 0,
    TIMER_PERIODIC
} timer_type_t;

/* Power states */
typedef enum {
    POWER_STATE_ACTIVE = 0,
    POWER_STATE_IDLE,
    POWER_STATE_SLEEP,
    POWER_STATE_DEEP_SLEEP
} power_state_t;

/* Device types */
typedef enum {
    DEVICE_TYPE_NONE = 0,
    DEVICE_TYPE_SERIAL,
    DEVICE_TYPE_I2C,
    DEVICE_TYPE_SPI,
    DEVICE_TYPE_GPIO,
    DEVICE_TYPE_ADC,
    DEVICE_TYPE_TIMER,
    DEVICE_TYPE_CUSTOM
} device_type_t;

/* Forward declarations */
typedef struct tcb tcb_t;
typedef struct semaphore semaphore_t;
typedef struct mutex mutex_t;
typedef struct queue queue_t;
typedef struct event_group event_group_t;
typedef struct timer timer_t;
typedef struct memory_pool memory_pool_t;
typedef struct device device_t;
typedef struct workqueue workqueue_t;
typedef struct work_item work_item_t;
typedef struct mailbox mailbox_t;

/* Task Control Block (TCB) */
struct tcb {
    uint32_t *stack_ptr;            // Current stack pointer
    uint32_t *stack_base;            // Stack base (for overflow detection)
    uint32_t stack_size;             // Stack size in words
    void (*task_function)(void *);   // Task entry point
    void *task_param;                // Task parameter
    uint8_t priority;                // Task priority (0 = highest)
    uint8_t base_priority;           // Original priority (for priority inheritance)
    task_state_t state;              // Current task state
    blocked_reason_t blocked_reason; // Why task is blocked
    uint32_t delay_ticks;            // Delay counter for sleep
    void *blocked_on;                // Pointer to object blocking this task
    char name[16];                   // Task name for debugging
    
    /* Linked list pointers */
    tcb_t *next;                     // Next task in list
    tcb_t *prev;                     // Previous task in list
    
    /* Mutex ownership */
    mutex_t *held_mutexes;           // Linked list of mutexes held by this task
    
    /* Statistics */
    uint32_t run_time_ticks;         // Total time task has run
    uint32_t context_switches;       // Number of times task has been switched to
    uint32_t stack_high_water_mark;  // Minimum free stack space
    uint32_t cpu_usage_percent;      // CPU usage percentage
    
    /* Timeouts */
    uint32_t timeout_ticks;          // Absolute timeout tick count
};

/* Semaphore structure */
struct semaphore {
    uint32_t count;                  // Current count
    uint32_t max_count;              // Maximum count (0 for binary semaphore)
    tcb_t *waiting_tasks;            // List of tasks waiting on this semaphore
    bool is_allocated;               // Whether this semaphore is in use
    char name[16];                   // Semaphore name
    uint32_t wait_count;             // Statistics: number of waits
    uint32_t signal_count;           // Statistics: number of signals
};

/* Mutex structure */
struct mutex {
    tcb_t *owner;                    // Task that currently owns the mutex
    uint8_t lock_count;              // Recursive lock count
    tcb_t *waiting_tasks;            // List of tasks waiting on this mutex
    bool is_allocated;               // Whether this mutex is in use
    mutex_t *next_in_task;           // Next mutex in task's held_mutexes list
    char name[16];                   // Mutex name
    uint32_t lock_count_total;       // Statistics: total locks
};

/* Message Queue structure */
struct queue {
    void *buffer;                    // Circular buffer for messages
    uint32_t item_size;              // Size of each item in bytes
    uint32_t max_items;              // Maximum number of items
    uint32_t head;                   // Head index
    uint32_t tail;                   // Tail index
    uint32_t count;                  // Current number of items
    tcb_t *waiting_send;             // Tasks waiting to send
    tcb_t *waiting_receive;          // Tasks waiting to receive
    bool is_allocated;               // Whether this queue is in use
    char name[16];                   // Queue name
    uint32_t high_water_mark;        // Maximum items ever in queue
};

/* Event Group structure */
struct event_group {
    uint32_t bits;                   // Current event bits
    tcb_t *waiting_tasks;            // List of tasks waiting on events
    bool is_allocated;               // Whether this event group is in use
    char name[16];                   // Event group name
};

/* Software Timer structure */
struct timer {
    bool is_active;                  // Timer is running
    bool is_allocated;               // Timer is allocated
    timer_type_t type;               // One-shot or periodic
    uint32_t period_ticks;           // Timer period in ticks
    uint32_t expiry_ticks;           // Absolute tick when timer expires
    void (*callback)(void *);        // Callback function
    void *callback_param;            // Parameter for callback
    char name[16];                   // Timer name
    timer_t *next;                   // Next timer in list
};

/* Memory Pool structure */
struct memory_pool {
    void *pool_start;                // Start of memory pool
    uint32_t block_size;             // Size of each block
    uint32_t num_blocks;             // Total number of blocks
    uint32_t free_blocks;            // Number of free blocks
    void *free_list;                 // Linked list of free blocks
    bool is_allocated;               // Whether this pool is in use
    char name[16];                   // Pool name
    mutex_t *pool_mutex;             // Mutex for thread safety
};

/* Mailbox structure (similar to queue but for pointers) */
struct mailbox {
    void **buffer;                   // Array of message pointers
    uint32_t max_msgs;               // Maximum number of messages
    uint32_t head;                   // Head index
    uint32_t tail;                   // Tail index
    uint32_t count;                  // Current number of messages
    tcb_t *waiting_send;             // Tasks waiting to send
    tcb_t *waiting_receive;          // Tasks waiting to receive
    bool is_allocated;               // Whether this mailbox is in use
    char name[16];                   // Mailbox name
};

/* Work Item structure */
struct work_item {
    void (*work_func)(void *);       // Work function to execute
    void *work_param;                // Parameter for work function
    work_item_t *next;               // Next work item
    bool is_pending;                 // Work is pending
};

/* Work Queue structure */
struct workqueue {
    work_item_t *work_list;          // List of pending work
    semaphore_t *work_sem;           // Semaphore for work availability
    tcb_t *worker_task;              // Worker task
    bool is_allocated;               // Whether this workqueue is in use
    char name[16];                   // Workqueue name
};

/* Device operations structure */
typedef struct {
    int (*open)(device_t *dev);
    int (*close)(device_t *dev);
    int (*read)(device_t *dev, void *buf, uint32_t size);
    int (*write)(device_t *dev, const void *buf, uint32_t size);
    int (*ioctl)(device_t *dev, uint32_t cmd, void *arg);
} device_ops_t;

/* Device structure */
struct device {
    device_type_t type;              // Device type
    const device_ops_t *ops;         // Device operations
    void *driver_data;               // Driver-specific data
    mutex_t *dev_mutex;              // Device mutex
    bool is_open;                    // Device is open
    bool is_allocated;               // Device is allocated
    char name[16];                   // Device name
};

/* System statistics structure */
typedef struct {
    uint32_t total_context_switches;
    uint32_t total_interrupts;
    uint32_t total_ticks;
    uint32_t idle_ticks;
    uint32_t cpu_usage_percent;
    uint32_t free_heap_bytes;
    uint32_t min_free_heap_bytes;
    uint32_t num_tasks;
    uint32_t num_ready_tasks;
    uint32_t num_blocked_tasks;
} system_stats_t;

/* Timeout values */
#define TIMEOUT_IMMEDIATE   0
#define TIMEOUT_INFINITE    0xFFFFFFFF

/* Event wait options */
#define EVENT_WAIT_ALL      0x01
#define EVENT_WAIT_CLEAR    0x02

/* ============================================================================
 * KERNEL API - Core Functions
 * ============================================================================ */

void kernel_init(void);
void kernel_start(void) __attribute__((noreturn));
uint32_t get_tick_count(void);
void kernel_get_stats(system_stats_t *stats);

/* ============================================================================
 * TASK MANAGEMENT API
 * ============================================================================ */

tcb_t* task_create(void (*task_function)(void *), void *param, uint8_t priority, 
                   uint32_t stack_size, const char *name);
int task_delete(tcb_t *task);
int task_suspend(tcb_t *task);
int task_resume(tcb_t *task);
void task_delay(uint32_t ms);
void task_yield(void);
tcb_t* task_get_current(void);
const char* task_get_name(tcb_t *task);
uint32_t task_get_stack_usage(tcb_t *task);

/* ============================================================================
 * SEMAPHORE API
 * ============================================================================ */

semaphore_t* semaphore_create(uint32_t initial_count, uint32_t max_count, const char *name);
int semaphore_delete(semaphore_t *sem);
int semaphore_wait(semaphore_t *sem, uint32_t timeout_ms);
int semaphore_signal(semaphore_t *sem);
int semaphore_signal_from_isr(semaphore_t *sem);
int semaphore_get_count(semaphore_t *sem);

/* ============================================================================
 * MUTEX API
 * ============================================================================ */

mutex_t* mutex_create(const char *name);
int mutex_delete(mutex_t *mutex);
int mutex_lock(mutex_t *mutex, uint32_t timeout_ms);
int mutex_unlock(mutex_t *mutex);

/* ============================================================================
 * MESSAGE QUEUE API
 * ============================================================================ */

queue_t* queue_create(uint32_t max_items, uint32_t item_size, const char *name);
int queue_delete(queue_t *queue);
int queue_send(queue_t *queue, const void *item, uint32_t timeout_ms);
int queue_receive(queue_t *queue, void *item, uint32_t timeout_ms);
int queue_send_from_isr(queue_t *queue, const void *item);
int queue_get_count(queue_t *queue);

/* ============================================================================
 * EVENT GROUP API
 * ============================================================================ */

event_group_t* event_create(const char *name);
int event_delete(event_group_t *event);
uint32_t event_set(event_group_t *event, uint32_t bits);
uint32_t event_set_from_isr(event_group_t *event, uint32_t bits);
uint32_t event_clear(event_group_t *event, uint32_t bits);
uint32_t event_wait(event_group_t *event, uint32_t bits, uint8_t options, uint32_t timeout_ms);

/* ============================================================================
 * SOFTWARE TIMER API
 * ============================================================================ */

timer_t* timer_create(const char *name, uint32_t period_ms, timer_type_t type,
                      void (*callback)(void *), void *param);
int timer_delete(timer_t *timer);
int timer_start(timer_t *timer);
int timer_stop(timer_t *timer);
int timer_reset(timer_t *timer);
int timer_change_period(timer_t *timer, uint32_t new_period_ms);
bool timer_is_active(timer_t *timer);

/* ============================================================================
 * MEMORY POOL API
 * ============================================================================ */

memory_pool_t* mempool_create(uint32_t block_size, uint32_t num_blocks, const char *name);
int mempool_delete(memory_pool_t *pool);
void* mempool_alloc(memory_pool_t *pool, uint32_t timeout_ms);
int mempool_free(memory_pool_t *pool, void *block);
uint32_t mempool_get_free_blocks(memory_pool_t *pool);

/* ============================================================================
 * MAILBOX API
 * ============================================================================ */

mailbox_t* mailbox_create(uint32_t max_msgs, const char *name);
int mailbox_delete(mailbox_t *mbox);
int mailbox_send(mailbox_t *mbox, void *msg, uint32_t timeout_ms);
int mailbox_receive(mailbox_t *mbox, void **msg, uint32_t timeout_ms);
int mailbox_get_count(mailbox_t *mbox);

/* ============================================================================
 * WORK QUEUE API
 * ============================================================================ */

workqueue_t* workqueue_create(const char *name, uint8_t priority);
int workqueue_delete(workqueue_t *wq);
int workqueue_submit(workqueue_t *wq, void (*work_func)(void *), void *param);

/* ============================================================================
 * DEVICE DRIVER API
 * ============================================================================ */

device_t* device_register(const char *name, device_type_t type, const device_ops_t *ops);
int device_unregister(device_t *dev);
device_t* device_get(const char *name);
int device_open(device_t *dev);
int device_close(device_t *dev);
int device_read(device_t *dev, void *buf, uint32_t size);
int device_write(device_t *dev, const void *buf, uint32_t size);
int device_ioctl(device_t *dev, uint32_t cmd, void *arg);

/* ============================================================================
 * POWER MANAGEMENT API
 * ============================================================================ */

void power_set_state(power_state_t state);
power_state_t power_get_state(void);
void power_register_sleep_callback(void (*callback)(void));
void power_register_wakeup_callback(void (*callback)(void));

/* ============================================================================
 * SHELL/CLI API
 * ============================================================================ */

typedef int (*shell_cmd_func_t)(int argc, char **argv);

typedef struct {
    const char *name;
    const char *help;
    shell_cmd_func_t func;
} shell_cmd_t;

int shell_register_command(const shell_cmd_t *cmd);
void shell_task(void *param);

/* Port-specific functions */
void port_init(void);
void port_start_first_task(void) __attribute__((noreturn));
void context_switch(void);
void SysTick_Handler(void);
void PendSV_Handler(void);

/* Internal kernel functions */
extern tcb_t *current_task;
extern tcb_t *next_task;
void schedule(void);
void enter_critical(void);
void exit_critical(void);

#endif /* KERNEL_H */
