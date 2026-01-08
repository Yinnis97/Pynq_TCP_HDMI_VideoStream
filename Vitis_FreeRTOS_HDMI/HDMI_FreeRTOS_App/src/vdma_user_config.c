#include "vdma_user_config.h"

XAxiVdma axi_vdma;
XAxiVdma_Config *axi_vdma_config;
XAxiVdma_DmaSetup axi_dma_read_config;

UINTPTR frame_buffer_addr[3];   // Using 3 frame buffers to match the hardware (IP) config

void Init_vdma_thread(void *p)
{
    // InitFrameBuffers_RedBlue();
    InitFrameBuffers_ZynqImage();
    InitVDMA();
    StartVDMA();

    while(!connection_index);
	while(1)
	{
		LoopVDMA();
		vTaskDelay(pdMS_TO_TICKS(1000));
	}
	vTaskDelete(NULL);
}

void InitFrameBuffers_ZynqImage(void)
{
    // Set up frame buffer addresses in DDR (with proper spacing)
    frame_buffer_addr[0] = FRAME_BUFFER_BASE_ADDR;
    frame_buffer_addr[1] = FRAME_BUFFER_BASE_ADDR + FRAME_SIZE_BYTES;
    frame_buffer_addr[2] = FRAME_BUFFER_BASE_ADDR + (2 * FRAME_SIZE_BYTES);

    xil_printf("Frame buffer addresses:\r\n");
    xil_printf("  Buffer 0: 0x%08X\r\n", (u32)frame_buffer_addr[0]);
    xil_printf("  Buffer 1: 0x%08X\r\n", (u32)frame_buffer_addr[1]);
    xil_printf("  Buffer 2: 0x%08X\r\n", (u32)frame_buffer_addr[2]);
    xil_printf("Frame size: %d bytes\r\n", FRAME_SIZE_BYTES);

    // Flush cache so VDMA sees the new contents
    Xil_DCacheFlushRange(FRAME_BUFFER_BASE_ADDR, 3 * FRAME_SIZE_BYTES);
}

void InitVDMA(void)
{
	int status;

	// Lookup config
	axi_vdma_config = XAxiVdma_LookupConfig(XPAR_AXI_VDMA_0_DEVICE_ID);
	if(!axi_vdma_config)
	{
		xil_printf("No VDMA found for ID %d\r\n", XPAR_AXI_VDMA_0_DEVICE_ID);
		// return XST_FAILURE;
	}

	xil_printf("VDMA Base Address: 0x%08X\r\n", (u32)axi_vdma_config->BaseAddress);

	status = XAxiVdma_CfgInitialize(&axi_vdma, axi_vdma_config, (UINTPTR)(axi_vdma_config->BaseAddress));
	if(status != XST_SUCCESS)
	{
		xil_printf("VDMA config init failed %d\r\n", status);
		// return XST_FAILURE;
	}

	status = XAxiVdma_Selftest(&axi_vdma);
	if (status != XST_SUCCESS)
	{
		xil_printf("VDMA selftest failed %d\r\n", status);
		// return XST_FAILURE;
	}

	xil_printf("VDMA selftest passed\r\n");

	// Configure read channel (MM2S)
	memset(&axi_dma_read_config, 0, sizeof(XAxiVdma_DmaSetup));
	axi_dma_read_config.VertSizeInput      = IMAGE_HEIGHT;
	axi_dma_read_config.HoriSizeInput      = IMAGE_WIDTH * IMAGE_BYTES_PER_PIXEL; // 24-bit RBG stream width
	axi_dma_read_config.Stride             = IMAGE_WIDTH * IMAGE_BYTES_PER_PIXEL; // memory width = 3 bytes
	axi_dma_read_config.FrameDelay         = 0;
	axi_dma_read_config.EnableCircularBuf  = 1;
	axi_dma_read_config.EnableSync         = 0;
	axi_dma_read_config.PointNum           = 0;
	axi_dma_read_config.EnableFrameCounter = 0;

	status = XAxiVdma_DmaConfig(&axi_vdma, XAXIVDMA_READ, &axi_dma_read_config);
	if(status != XST_SUCCESS)
	{
		xil_printf("Read channel config failed %d\r\n", status);
		// return XST_FAILURE;
	}

	// Set all 3 frame buffer addresses
	status = XAxiVdma_DmaSetBufferAddr(&axi_vdma, XAXIVDMA_READ, frame_buffer_addr);
	if(status != XST_SUCCESS)
	{
		xil_printf("Set buffer addr failed %d\r\n", status);
		// return XST_FAILURE;
	}
}

void StartVDMA(void)
{
	int status;

	status = XAxiVdma_DmaStart(&axi_vdma, XAXIVDMA_READ);
	if(status != XST_SUCCESS)
	{
		xil_printf("VDMA start failed %d\r\n", status);
		// return XST_FAILURE;
	}

	xil_printf("VDMA started successfully. Check display for left=red / right=blue pattern.\r\n");
}

// Simple nearest-neighbor scaling: 320x240 -> 1280x720
void ScaleFrame_NearestNeighbor(char* input, char* output)
{
    // Each input pixel maps to SCALE_X × SCALE_Y output pixels
    // 320x240 -> 1280x720 means each pixel becomes 4x3 = 12 pixels

    for(int y = 0; y < INPUT_HEIGHT; y++)
    {
        for(int x = 0; x < INPUT_WIDTH; x++)
        {
            // Get input pixel RBG -> Datasheet !!!!!!!!!!!!!!!!!!!!!!!!!!!!!!
            int input_idx = (y * INPUT_WIDTH + x) * 3;
            char r = input[input_idx + 1];
            char g = input[input_idx + 2];
            char b = input[input_idx + 0];

            // Replicate to 4x3 block in output
            for(int dy = 0; dy < SCALE_Y; dy++)
            {
                for(int dx = 0; dx < SCALE_X; dx++)
                {
                    int out_y = y * SCALE_Y + dy;
                    int out_x = x * SCALE_X + dx;
                    int output_idx = (out_y * OUTPUT_WIDTH + out_x) * 3;

                    output[output_idx + 0] = r;
                    output[output_idx + 1] = g;
                    output[output_idx + 2] = b;
                }
            }
        }
    }
}

void LoopVDMA(void)
{
	if(xSemaphoreTake(buffer_mutex, portMAX_DELAY) == pdTRUE)
	{
        // Scale the 320x240 input to 1280x720 for each buffer
        for (int i = 0; i < 3; ++i)
        {
            ScaleFrame_NearestNeighbor(Frame_Buffer, (char*)frame_buffer_addr[i]);
        }

		// Flush cache so VDMA sees the new contents
		Xil_DCacheFlushRange(FRAME_BUFFER_BASE_ADDR, 3 * FRAME_SIZE_BYTES);

		Send_Data = true;
		xSemaphoreGive(buffer_mutex);
	}

}
