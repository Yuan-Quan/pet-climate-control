#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <freertos/queue.h>

/**
 * FreeRTOS Task Management
 * Provides utilities for creating and managing FreeRTOS tasks on ESP32
 *
 * Single file implementation - all declarations and implementations in one place
 * for better readability and maintainability.
 */

// Task priorities (higher number = higher priority)
#define TASK_PRIORITY_LOW (tskIDLE_PRIORITY + 1)
#define TASK_PRIORITY_MEDIUM (tskIDLE_PRIORITY + 2)
#define TASK_PRIORITY_HIGH (tskIDLE_PRIORITY + 3)

// Stack sizes in words (not bytes)
#define STACK_SIZE_SMALL (2048 / sizeof(StackType_t))
#define STACK_SIZE_MEDIUM (4096 / sizeof(StackType_t))
#define STACK_SIZE_LARGE (8192 / sizeof(StackType_t))

// Function declarations
void create_task(TaskFunction_t taskFunction, const char *taskName,
                 const uint32_t stackSize, UBaseType_t priority, BaseType_t coreId);
void example_task(void *pvParameters);

// ============================================================================
// IMPLEMENTATIONS
// ============================================================================

/**
 * Create a FreeRTOS task on a specific core
 */
void create_task(TaskFunction_t taskFunction, const char *taskName,
                 const uint32_t stackSize, UBaseType_t priority, BaseType_t coreId)
{
    xTaskCreatePinnedToCore(
        taskFunction, // Task function
        taskName,     // Task name (for debugging)
        stackSize,    // Stack size in words
        NULL,         // Task parameter
        priority,     // Priority
        NULL,         // Task handle (not needed here)
        coreId        // Core ID (0 or 1)
    );
}

/**
 * Example task - blinks LED or prints to serial
 * Demonstrates FreeRTOS task structure
 */
void example_task(void *pvParameters)
{
    const char *taskName = pcTaskGetName(NULL);
    uint32_t loopCount = 0;

    Serial.println("[" + String(taskName) + "] Task started on core " + String(xPortGetCoreID()));

    while (1)
    {
        loopCount++;
        Serial.println("[" + String(taskName) + "] Loop: " + String(loopCount));

        // Delay 1000ms (1 second)
        vTaskDelay(pdMS_TO_TICKS(1000));
    }

    // This line should never be reached, but for good practice:
    vTaskDelete(NULL);
}
