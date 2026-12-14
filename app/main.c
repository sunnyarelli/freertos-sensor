#include "FreeRTOS.h"
#include "task.h"

#include "app.h"
#include "bsp.h"

int main(void)
{
    bsp_init();
    app_start();
    vTaskStartScheduler();      /* does not return unless the scheduler could not start */
    bsp_exit(4);
    for (;;) { }
}
