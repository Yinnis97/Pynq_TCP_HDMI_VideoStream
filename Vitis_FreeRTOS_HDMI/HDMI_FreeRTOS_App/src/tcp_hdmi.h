#ifndef _TCP_HDMI_
#define _TCP_HDMI_


#include <stdio.h>
#include <string.h>
#include <stdbool.h>

#include "lwip/sockets.h"
#include "netif/xadapter.h"
#include "lwipopts.h"
#include "xil_printf.h"
#include "FreeRTOS.h"
#include "task.h"
#include "semphr.h"
#include "xparameters.h"
#include "platform_config.h"

#if LWIP_DHCP==1
#include "lwip/dhcp.h"
#endif

#define THREAD_STACKSIZE 				1024									// The Thread stack size in bytes.
#define MAX_CONNECTIONS 				8										// Max amount of connections
#define PIXEL_SIZE_BYTES				3 				 						// RGB pixel value
#define FRAME_RESOLUTION				(320 * 240)	     						// Resolution of 1 frame
#define FRAME_BUFFER_SIZE_BYTES			(PIXEL_SIZE_BYTES * FRAME_RESOLUTION)  	// Width * Height * RGB //2048


// Port being used
extern u16_t echo_port;

// All sockets of clients
extern int new_sd[MAX_CONNECTIONS];

// Counter for amount of connections
extern int connection_index;

// Boolean for sending data once buffer is full.
extern _Bool Send_Data;

// Global buffer for frame data, used in sending and receiving.
extern char Frame_Buffer[FRAME_BUFFER_SIZE_BYTES];

// Buffer semaphore
extern SemaphoreHandle_t buffer_mutex;

// Buffers for sending and writing.
extern char recv_buf[FRAME_BUFFER_SIZE_BYTES];
extern char send_buf[FRAME_BUFFER_SIZE_BYTES];

// DHCP
#if LWIP_DHCP==1
extern volatile int dhcp_timoutcntr;
err_t dhcp_start(struct netif *netif);
#endif

// LWIP data structure
extern struct netif server_netif;
extern struct netif *echo_netif;

// Function prototypes
int main_thread();
void listen_thread(void *p);
void lwip_init();
void Connection_Thread(void *p);
void Send_Thread(void *p);
void Recv_Thread(void *p);

#endif
