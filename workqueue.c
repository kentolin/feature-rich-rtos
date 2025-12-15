/**
 * workqueue.c - Work Queue and Mailbox Implementation
 * 
 * Work queues for deferred processing
 * Mailboxes for pointer-based messaging
 */

#include "kernel.h"
#include <string.h>

/* ============================================================================
 * WORK QUEUE IMPLEMENTATION
 * ============================================================================ */

static workqueue_t workqueues[MAX_WORKQUEUES];
static work_item_t work_items[MAX_WORKQUEUES * 16];  // Pool of work items
static uint32_t work_item_index = 0;

/* Worker task function */
static void workqueue_worker(void *param) {
    workqueue_t *wq = (workqueue_t *)param;
    
    while (1) {
        /* Wait for work */
        semaphore_wait(wq->work_sem, TIMEOUT_INFINITE);
        
        /* Process all pending work */
        enter_critical();
        work_item_t *work = wq->work_list;
        if (work != NULL) {
            wq->work_list = work->next;
        }
        exit_critical();
        
        if (work != NULL) {
            /* Execute work function */
            if (work->work_func != NULL) {
                work->work_func(work->work_param);
            }
            work->is_pending = false;
        }
    }
}

workqueue_t* workqueue_create(const char *name, uint8_t priority) {
    enter_critical();
    
    /* Find free workqueue */
    workqueue_t *wq = NULL;
    for (int i = 0; i < MAX_WORKQUEUES; i++) {
        if (!workqueues[i].is_allocated) {
            wq = &workqueues[i];
            break;
        }
    }
    
    if (wq == NULL) {
        exit_critical();
        return NULL;
    }
    
    /* Initialize workqueue */
    wq->work_list = NULL;
    wq->is_allocated = true;
    strncpy(wq->name, name, sizeof(wq->name) - 1);
    wq->name[sizeof(wq->name) - 1] = '\0';
    
    /* Create semaphore for work notification */
    wq->work_sem = semaphore_create(0, 1000, name);
    if (wq->work_sem == NULL) {
        wq->is_allocated = false;
        exit_critical();
        return NULL;
    }
    
    exit_critical();
    
    /* Create worker task */
    char task_name[16];
    snprintf(task_name, sizeof(task_name), "wq_%s", name);
    wq->worker_task = task_create(workqueue_worker, wq, priority, STACK_SIZE, task_name);
    
    if (wq->worker_task == NULL) {
        semaphore_delete(wq->work_sem);
        wq->is_allocated = false;
        return NULL;
    }
    
    return wq;
}

int workqueue_delete(workqueue_t *wq) {
    if (wq == NULL || !wq->is_allocated) {
        return -1;
    }
    
    /* Delete worker task */
    if (wq->worker_task != NULL) {
        task_delete(wq->worker_task);
    }
    
    /* Delete semaphore */
    if (wq->work_sem != NULL) {
        semaphore_delete(wq->work_sem);
    }
    
    wq->is_allocated = false;
    return 0;
}

int workqueue_submit(workqueue_t *wq, void (*work_func)(void *), void *param) {
    if (wq == NULL || !wq->is_allocated || work_func == NULL) {
        return -1;
    }
    
    enter_critical();
    
    /* Allocate work item */
    if (work_item_index >= (MAX_WORKQUEUES * 16)) {
        exit_critical();
        return -1;  // Out of work items
    }
    
    work_item_t *work = &work_items[work_item_index++];
    work->work_func = work_func;
    work->work_param = param;
    work->next = NULL;
    work->is_pending = true;
    
    /* Add to work list */
    if (wq->work_list == NULL) {
        wq->work_list = work;
    } else {
        work_item_t *current = wq->work_list;
        while (current->next != NULL) {
            current = current->next;
        }
        current->next = work;
    }
    
    exit_critical();
    
    /* Signal worker task */
    semaphore_signal(wq->work_sem);
    
    return 0;
}

/* ============================================================================
 * MAILBOX IMPLEMENTATION
 * ============================================================================ */

static mailbox_t mailboxes[MAX_MAILBOXES];
static void **mailbox_buffers[MAX_MAILBOXES];  // Pointer arrays

mailbox_t* mailbox_create(uint32_t max_msgs, const char *name) {
    if (max_msgs == 0) {
        return NULL;
    }
    
    enter_critical();
    
    /* Find free mailbox */
    mailbox_t *mbox = NULL;
    int index = -1;
    for (int i = 0; i < MAX_MAILBOXES; i++) {
        if (!mailboxes[i].is_allocated) {
            mbox = &mailboxes[i];
            index = i;
            break;
        }
    }
    
    if (mbox == NULL) {
        exit_critical();
        return NULL;
    }
    
    /* Allocate buffer */
    void **buffer = (void **)mempool_alloc(NULL, TIMEOUT_IMMEDIATE);
    if (buffer == NULL) {
        /* Use static allocation */
        static uint8_t mailbox_static_mem[MAX_MAILBOXES * 64 * sizeof(void*)] __attribute__((aligned(4)));
        static uint32_t mailbox_mem_offset = 0;
        
        uint32_t needed = max_msgs * sizeof(void*);
        if (mailbox_mem_offset + needed > sizeof(mailbox_static_mem)) {
            exit_critical();
            return NULL;
        }
        
        buffer = (void **)&mailbox_static_mem[mailbox_mem_offset];
        mailbox_mem_offset += needed;
    }
    
    mailbox_buffers[index] = buffer;
    
    /* Initialize mailbox */
    mbox->buffer = buffer;
    mbox->max_msgs = max_msgs;
    mbox->head = 0;
    mbox->tail = 0;
    mbox->count = 0;
    mbox->waiting_send = NULL;
    mbox->waiting_receive = NULL;
    mbox->is_allocated = true;
    strncpy(mbox->name, name, sizeof(mbox->name) - 1);
    mbox->name[sizeof(mbox->name) - 1] = '\0';
    
    exit_critical();
    return mbox;
}

int mailbox_delete(mailbox_t *mbox) {
    if (mbox == NULL || !mbox->is_allocated) {
        return -1;
    }
    
    enter_critical();
    
    /* Wake up all waiting tasks */
    while (mbox->waiting_send != NULL) {
        tcb_t *task = mbox->waiting_send;
        // Remove and wake task (implementation similar to semaphore)
        task = task->next;  // Simplified
    }
    
    while (mbox->waiting_receive != NULL) {
        tcb_t *task = mbox->waiting_receive;
        // Remove and wake task
        task = task->next;  // Simplified
    }
    
    mbox->is_allocated = false;
    
    exit_critical();
    return 0;
}

int mailbox_send(mailbox_t *mbox, void *msg, uint32_t timeout_ms) {
    if (mbox == NULL || !mbox->is_allocated) {
        return -1;
    }
    
    enter_critical();
    
    /* Check if space available */
    if (mbox->count < mbox->max_msgs) {
        /* Add message to buffer */
        mbox->buffer[mbox->tail] = msg;
        mbox->tail = (mbox->tail + 1) % mbox->max_msgs;
        mbox->count++;
        
        /* Wake up receiving task if any */
        if (mbox->waiting_receive != NULL) {
            // Wake first waiting receiver
            // Implementation similar to semaphore_signal
        }
        
        exit_critical();
        return 0;
    }
    
    /* Mailbox full */
    if (timeout_ms == TIMEOUT_IMMEDIATE) {
        exit_critical();
        return -1;
    }
    
    /* Block current task */
    // Implementation similar to queue_send
    
    exit_critical();
    return -1;  // Simplified - would block in real implementation
}

int mailbox_receive(mailbox_t *mbox, void **msg, uint32_t timeout_ms) {
    if (mbox == NULL || !mbox->is_allocated || msg == NULL) {
        return -1;
    }
    
    enter_critical();
    
    /* Check if message available */
    if (mbox->count > 0) {
        /* Get message from buffer */
        *msg = mbox->buffer[mbox->head];
        mbox->head = (mbox->head + 1) % mbox->max_msgs;
        mbox->count--;
        
        /* Wake up sending task if any */
        if (mbox->waiting_send != NULL) {
            // Wake first waiting sender
        }
        
        exit_critical();
        return 0;
    }
    
    /* Mailbox empty */
    if (timeout_ms == TIMEOUT_IMMEDIATE) {
        exit_critical();
        return -1;
    }
    
    /* Block current task */
    // Implementation similar to queue_receive
    
    exit_critical();
    return -1;  // Simplified - would block in real implementation
}

int mailbox_get_count(mailbox_t *mbox) {
    if (mbox == NULL || !mbox->is_allocated) {
        return -1;
    }
    return mbox->count;
}
