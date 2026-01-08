

#include "vdma_user_config.h"

int main()
{
    init_platform();

    print("Hello HDMI Display static image\n\r");

	sys_thread_new("main_thrd", (void(*)(void*))main_thread, 0,
	                THREAD_STACKSIZE,
	                3);

	sys_thread_new("vdma_thrd", (void(*)(void*))Init_vdma_thread, 0,
	                THREAD_STACKSIZE,
	                DEFAULT_THREAD_PRIO);

	vTaskStartScheduler();

    cleanup_platform();
    return 0;
}


