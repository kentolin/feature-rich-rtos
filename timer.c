/**
 * timer.c - Software Timer Implementation
 * 
 * Supports one-shot and periodic timers with callbacks
 */

#include "kernel.h"
#include <string.h>

/* Timer list (sorted by expiry time) */
static timer_t timers[MAX_TIMERS];
static timer_t *active_timer_list = NULL;

/* External references */
extern volatile uint32_t system_ticks;

/* ============================================================================
 * TIMER MANAGEMENT
 * ============================================================================ */

timer_t* timer_create(const char *name, uint32_t period_ms, timer_type_t type,
                      void (*callback)(void *), void *param) {
    if (callback == NULL || period_ms == 0) {
        return NULL;
    }
    
    enter_critical();
    
    /* Find free timer */
    timer_t *timer = NULL;
    for (int i = 0; i < MAX_TIMERS; i++) {
        if (!timers[i].is_allocated) {
            timer = &timers[i];
            break;
        }
    }
    
    if (timer == NULL) {
        exit_critical();
        return NULL;
    }
    
    /* Initialize timer */
    timer->is_active = false;
    timer->is_allocated = true;
    timer->type = type;
    timer->period_ticks = period_ms;
    timer->expiry_ticks = 0;
    timer->callback = callback;
    timer->callback_param = param;
    timer->next = NULL;
    strncpy(timer->name, name, sizeof(timer->name) - 1);
    timer->name[sizeof(timer->name) - 1] = '\0';
    
    exit_critical();
    return timer;
}

int timer_delete(timer_t *timer) {
    if (timer == NULL || !timer->is_allocated) {
        return -1;
    }
    
    enter_critical();
    
    /* Stop timer if active */
    if (timer->is_active) {
        timer_stop(timer);
    }
    
    timer->is_allocated = false;
    
    exit_critical();
    return 0;
}

int timer_start(timer_t *timer) {
    if (timer == NULL || !timer->is_allocated) {
        return -1;
    }
    
    enter_critical();
    
    /* Set expiry time */
    timer->expiry_ticks = system_ticks + timer->period_ticks;
    timer->is_active = true;
    
    /* Insert into active timer list (sorted by expiry time) */
    if (active_timer_list == NULL || timer->expiry_ticks < active_timer_list->expiry_ticks) {
        /* Insert at head */
        timer->next = active_timer_list;
        active_timer_list = timer;
    } else {
        /* Find insertion point */
        timer_t *current = active_timer_list;
        while (current->next != NULL && current->next->expiry_ticks <= timer->expiry_ticks) {
            current = current->next;
        }
        timer->next = current->next;
        current->next = timer;
    }
    
    exit_critical();
    return 0;
}

int timer_stop(timer_t *timer) {
    if (timer == NULL || !timer->is_allocated) {
        return -1;
    }
    
    enter_critical();
    
    if (!timer->is_active) {
        exit_critical();
        return 0;
    }
    
    /* Remove from active timer list */
    if (active_timer_list == timer) {
        active_timer_list = timer->next;
    } else {
        timer_t *current = active_timer_list;
        while (current != NULL && current->next != timer) {
            current = current->next;
        }
        if (current != NULL) {
            current->next = timer->next;
        }
    }
    
    timer->is_active = false;
    timer->next = NULL;
    
    exit_critical();
    return 0;
}

int timer_reset(timer_t *timer) {
    if (timer == NULL || !timer->is_allocated) {
        return -1;
    }
    
    timer_stop(timer);
    return timer_start(timer);
}

int timer_change_period(timer_t *timer, uint32_t new_period_ms) {
    if (timer == NULL || !timer->is_allocated || new_period_ms == 0) {
        return -1;
    }
    
    bool was_active = timer->is_active;
    
    if (was_active) {
        timer_stop(timer);
    }
    
    timer->period_ticks = new_period_ms;
    
    if (was_active) {
        timer_start(timer);
    }
    
    return 0;
}

bool timer_is_active(timer_t *timer) {
    if (timer == NULL || !timer->is_allocated) {
        return false;
    }
    return timer->is_active;
}

/* ============================================================================
 * TIMER PROCESSING (Called from SysTick)
 * ============================================================================ */

void timer_tick_handler(void) {
    /* Called from SysTick interrupt - already in critical section */
    
    timer_t *timer = active_timer_list;
    
    while (timer != NULL && timer->expiry_ticks <= system_ticks) {
        /* Timer has expired */
        timer_t *expired_timer = timer;
        timer = timer->next;
        
        /* Remove from active list */
        active_timer_list = timer;
        expired_timer->next = NULL;
        
        /* Call callback (outside critical section) */
        exit_critical();
        if (expired_timer->callback != NULL) {
            expired_timer->callback(expired_timer->callback_param);
        }
        enter_critical();
        
        /* Restart if periodic */
        if (expired_timer->type == TIMER_PERIODIC && expired_timer->is_allocated) {
            expired_timer->expiry_ticks = system_ticks + expired_timer->period_ticks;
            
            /* Reinsert into active list */
            if (active_timer_list == NULL || 
                expired_timer->expiry_ticks < active_timer_list->expiry_ticks) {
                expired_timer->next = active_timer_list;
                active_timer_list = expired_timer;
            } else {
                timer_t *current = active_timer_list;
                while (current->next != NULL && 
                       current->next->expiry_ticks <= expired_timer->expiry_ticks) {
                    current = current->next;
                }
                expired_timer->next = current->next;
                current->next = expired_timer;
            }
        } else {
            expired_timer->is_active = false;
        }
        
        /* Get next timer */
        timer = active_timer_list;
    }
}
