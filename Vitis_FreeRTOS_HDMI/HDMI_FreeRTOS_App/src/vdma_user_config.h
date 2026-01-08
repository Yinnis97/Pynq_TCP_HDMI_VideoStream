#ifndef _VDMA_USER_CONFIG_
#define _VDMA_USER_CONFIG_

#include <stdio.h>
#include <string.h>
#include "sleep.h"
#include "platform.h"
#include "xil_printf.h"
#include "xparameters.h"
#include "xaxivdma.h"
#include "xaxivdma_hw.h"
#include "xil_cache.h"
//#include "image.h"
#include "tcp_hdmi.h"

//----- AXI VDMA + DDR -----
#define AXI_VDMA_ID            XPAR_AXI_VDMA_0_DEVICE_ID
#define AXI_VDMA_STREAM_WIDTH  24 // 24bit

#define DDR_BASE_ADDR    	   XPAR_PS7_DDR_0_S_AXI_BASEADDR
// Use 16 MB offset to avoid overwriting actual code regions at the beginning of the DDR!
#define FRAME_BUFFER_BASE_ADDR   (DDR_BASE_ADDR + 0x01000000)

// The Video Timing Controller is configured in 720p mode (1280*720)
#define IMAGE_WIDTH            1280
#define IMAGE_HEIGHT           720
#define IMAGE_BYTES_PER_PIXEL  3   // RBG packing, no padding
#define FRAME_SIZE_BYTES       (IMAGE_WIDTH * IMAGE_HEIGHT * IMAGE_BYTES_PER_PIXEL)

// Scaling parameters
#define INPUT_WIDTH  320
#define INPUT_HEIGHT 240
#define OUTPUT_WIDTH IMAGE_WIDTH
#define OUTPUT_HEIGHT IMAGE_HEIGHT

// Scale factors (fixed-point for efficiency)
#define SCALE_X 4  // 1280/320 = 4
#define SCALE_Y 3  // 720/240 = 3

void Init_vdma_thread(void *p);
void InitFrameBuffers_ZynqImage(void);
void InitVDMA(void);
void StartVDMA(void);
void LoopVDMA(void);

extern XAxiVdma axi_vdma;
extern XAxiVdma_Config *axi_vdma_config;
extern XAxiVdma_DmaSetup axi_dma_read_config;

extern UINTPTR frame_buffer_addr[3];   // Using 3 frame buffers to match the hardware (IP) config

#endif
