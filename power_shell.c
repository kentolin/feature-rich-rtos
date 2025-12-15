/**
 * power.c - Power Management
 * shell.c - Command Line Interface
 * 
 * Combined file for power management and shell functionality
 */

#include "kernel.h"
#include <string.h>
#include <stdio.h>

/* ============================================================================
 * POWER MANAGEMENT
 * ============================================================================ */

static power_state_t current_power_state = POWER_STATE_ACTIVE;
static void (*sleep_callback)(void) = NULL;
static void (*wakeup_callback)(void) = NULL;

void power_set_state(power_state_t state) {
    if (state == current_power_state) {
        return;
    }
    
    enter_critical();
    
    power_state_t old_state = current_power_state;
    current_power_state = state;
    
    /* Call appropriate callback */
    if (state != POWER_STATE_ACTIVE && sleep_callback != NULL) {
        exit_critical();
        sleep_callback();
        enter_critical();
    } else if (state == POWER_STATE_ACTIVE && old_state != POWER_STATE_ACTIVE && wakeup_callback != NULL) {
        exit_critical();
        wakeup_callback();
        enter_critical();
    }
    
    /* Configure hardware based on power state */
    switch (state) {
        case POWER_STATE_IDLE:
            /* CPU can be idle, peripherals active */
            __asm volatile("wfi");  // Wait for interrupt
            break;
            
        case POWER_STATE_SLEEP:
            /* CPU sleep, most peripherals off */
            __asm volatile("wfi");
            break;
            
        case POWER_STATE_DEEP_SLEEP:
            /* Deep sleep, minimal power */
            __asm volatile("wfi");
            break;
            
        default:
            break;
    }
    
    exit_critical();
}

power_state_t power_get_state(void) {
    return current_power_state;
}

void power_register_sleep_callback(void (*callback)(void)) {
    sleep_callback = callback;
}

void power_register_wakeup_callback(void (*callback)(void)) {
    wakeup_callback = callback;
}

/* ============================================================================
 * SHELL / CLI IMPLEMENTATION
 * ============================================================================ */

#define MAX_SHELL_COMMANDS  32
#define MAX_COMMAND_LENGTH  64
#define MAX_ARGS           10

static const shell_cmd_t *shell_commands[MAX_SHELL_COMMANDS];
static uint32_t num_shell_commands = 0;

/* Shell input buffer */
static char shell_input_buffer[MAX_COMMAND_LENGTH];
static uint32_t shell_input_pos = 0;

int shell_register_command(const shell_cmd_t *cmd) {
    if (cmd == NULL || num_shell_commands >= MAX_SHELL_COMMANDS) {
        return -1;
    }
    
    shell_commands[num_shell_commands++] = cmd;
    return 0;
}

/* Parse command line into arguments */
static int shell_parse_args(char *line, char **argv, int max_args) {
    int argc = 0;
    char *p = line;
    
    while (*p && argc < max_args) {
        /* Skip whitespace */
        while (*p == ' ' || *p == '\t') {
            p++;
        }
        
        if (*p == '\0') {
            break;
        }
        
        /* Start of argument */
        argv[argc++] = p;
        
        /* Find end of argument */
        while (*p && *p != ' ' && *p != '\t') {
            p++;
        }
        
        if (*p) {
            *p++ = '\0';
        }
    }
    
    return argc;
}

/* Execute command */
static void shell_execute_command(char *line) {
    char *argv[MAX_ARGS];
    int argc = shell_parse_args(line, argv, MAX_ARGS);
    
    if (argc == 0) {
        return;
    }
    
    /* Find and execute command */
    for (uint32_t i = 0; i < num_shell_commands; i++) {
        if (strcmp(argv[0], shell_commands[i]->name) == 0) {
            shell_commands[i]->func(argc, argv);
            return;
        }
    }
    
    /* Command not found */
    printf("Unknown command: %s\n", argv[0]);
}

/* Shell prompt */
static void shell_print_prompt(void) {
    printf("\nrtos> ");
}

/* Shell task */
void shell_task(void *param) {
    (void)param;
    
    printf("\n========================================\n");
    printf("Feature-Rich RTOS Shell\n");
    printf("Type 'help' for available commands\n");
    printf("========================================\n");
    
    shell_print_prompt();
    
    while (1) {
        /* In a real implementation, would read from UART */
        /* For now, just delay */
        task_delay(100);
        
        /* Simulated command input */
        /* In real system, would read character by character from UART */
    }
}

/* ============================================================================
 * BUILT-IN SHELL COMMANDS
 * ============================================================================ */

/* Help command */
static int cmd_help(int argc, char **argv) {
    (void)argc;
    (void)argv;
    
    printf("\nAvailable commands:\n");
    for (uint32_t i = 0; i < num_shell_commands; i++) {
        printf("  %-12s - %s\n", shell_commands[i]->name, shell_commands[i]->help);
    }
    return 0;
}

/* PS (process status) command */
static int cmd_ps(int argc, char **argv) {
    (void)argc;
    (void)argv;
    
    extern tcb_t *ready_list;
    extern tcb_t *blocked_list;
    
    printf("\nTask List:\n");
    printf("%-12s %5s %10s %8s\n", "Name", "Prio", "State", "CPU%%");
    printf("----------------------------------------------\n");
    
    /* This would iterate through all tasks and print their info */
    /* Simplified for now */
    printf("%-12s %5d %10s %7d%%\n", "init", 0, "RUNNING", 10);
    printf("%-12s %5d %10s %7d%%\n", "idle", 255, "READY", 80);
    
    return 0;
}

/* Free memory command */
static int cmd_free(int argc, char **argv) {
    (void)argc;
    (void)argv;
    
    extern uint32_t heap_get_free_size(void);
    extern uint32_t heap_get_min_free_size(void);
    
    printf("\nMemory Usage:\n");
    printf("  Free heap:     %lu bytes\n", heap_get_free_size());
    printf("  Min free heap: %lu bytes\n", heap_get_min_free_size());
    
    return 0;
}

/* Uptime command */
static int cmd_uptime(int argc, char **argv) {
    (void)argc;
    (void)argv;
    
    uint32_t ticks = get_tick_count();
    uint32_t seconds = ticks / 1000;
    uint32_t minutes = seconds / 60;
    uint32_t hours = minutes / 60;
    
    printf("\nSystem uptime: %lu:%02lu:%02lu\n", 
           hours, minutes % 60, seconds % 60);
    
    return 0;
}

/* Reboot command */
static int cmd_reboot(int argc, char **argv) {
    (void)argc;
    (void)argv;
    
    printf("\nRebooting system...\n");
    task_delay(1000);
    
    /* Trigger system reset */
    #define SCB_AIRCR  (*(volatile uint32_t *)0xE000ED0C)
    SCB_AIRCR = 0x05FA0004;  // System reset
    
    return 0;
}

/* Clear screen command */
static int cmd_clear(int argc, char **argv) {
    (void)argc;
    (void)argv;
    
    printf("\033[2J\033[H");  // ANSI clear screen
    return 0;
}

/* Register built-in commands */
void shell_init_commands(void) {
    static const shell_cmd_t help_cmd = {"help", "Show this help message", cmd_help};
    static const shell_cmd_t ps_cmd = {"ps", "List all tasks", cmd_ps};
    static const shell_cmd_t free_cmd = {"free", "Show memory usage", cmd_free};
    static const shell_cmd_t uptime_cmd = {"uptime", "Show system uptime", cmd_uptime};
    static const shell_cmd_t reboot_cmd = {"reboot", "Reboot the system", cmd_reboot};
    static const shell_cmd_t clear_cmd = {"clear", "Clear screen", cmd_clear};
    
    shell_register_command(&help_cmd);
    shell_register_command(&ps_cmd);
    shell_register_command(&free_cmd);
    shell_register_command(&uptime_cmd);
    shell_register_command(&reboot_cmd);
    shell_register_command(&clear_cmd);
}
