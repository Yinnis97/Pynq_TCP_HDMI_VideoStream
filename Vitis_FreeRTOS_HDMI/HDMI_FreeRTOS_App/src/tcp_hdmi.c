#include "tcp_hdmi.h"

// Port being used
u16_t echo_port = 7;

// All sockets of clients
int new_sd[MAX_CONNECTIONS];

// Counter for amount of connections
int connection_index;

// Boolean for sending data once buffer is full.
_Bool Send_Data = false;

// Global buffer for frame data, used in sending and receiving.
char Frame_Buffer[FRAME_BUFFER_SIZE_BYTES];

// Buffer semaphore
SemaphoreHandle_t buffer_mutex;

// Buffers for sending and writing.
char recv_buf[FRAME_BUFFER_SIZE_BYTES];
char send_buf[FRAME_BUFFER_SIZE_BYTES];

struct netif server_netif;
struct netif *echo_netif;

void print_ip(char *msg, ip_addr_t *ip)
{
	xil_printf(msg);
	xil_printf("%d.%d.%d.%d\n\r", ip4_addr1(ip), ip4_addr2(ip),
			ip4_addr3(ip), ip4_addr4(ip));
}

void print_ip_settings(ip_addr_t *ip, ip_addr_t *mask, ip_addr_t *gw)
{

	print_ip("Board IP: ", ip);
	print_ip("Netmask : ", mask);
	print_ip("Gateway : ", gw);
}

void network_thread(void *p)
{
    struct netif *netif;
    /* the mac address of the board. this should be unique per board */
    unsigned char mac_ethernet_address[] = { 0x00, 0x0a, 0x35, 0x00, 0x01, 0x02 };
#if LWIP_IPV6==0
    ip_addr_t ipaddr, netmask, gw;
#if LWIP_DHCP==1
    int mscnt = 0;
#endif
#endif

    netif = &server_netif;

    xil_printf("\r\n\r\n");
    xil_printf("-----lwIP Socket Mode Echo server Demo Application ------\r\n");

#if LWIP_DHCP==1
	ipaddr.addr = 0;
	gw.addr = 0;
	netmask.addr = 0;
#endif

#if LWIP_IPV6==0
    /* Add network interface to the netif_list, and set it as default */
    if (!xemac_add(netif, &ipaddr, &netmask, &gw, mac_ethernet_address, PLATFORM_EMAC_BASEADDR)) {
	xil_printf("Error adding N/W interface\r\n");
	return;
    }
#endif

    netif_set_default(netif);

    /* specify that the network if is up */
    netif_set_up(netif);

    /* start packet receive thread - required for lwIP operation */
    sys_thread_new("xemacif_input_thread", (void(*)(void*))xemacif_input_thread, netif,
            THREAD_STACKSIZE,
            DEFAULT_THREAD_PRIO);


#if LWIP_DHCP==1
    dhcp_start(netif);
    while (1) {
		vTaskDelay(DHCP_FINE_TIMER_MSECS / portTICK_RATE_MS);
		dhcp_fine_tmr();
		mscnt += DHCP_FINE_TIMER_MSECS;
		if (mscnt >= DHCP_COARSE_TIMER_SECS*1000) {
			dhcp_coarse_tmr();
			mscnt = 0;
		}
	}
#endif

    return;
}

int main_thread()
{
	/* initialize lwIP before calling sys_thread_new */
    lwip_init();

    /* any thread using lwIP should be created using sys_thread_new */
    sys_thread_new("NW_THRD", network_thread, NULL,
		THREAD_STACKSIZE,
            DEFAULT_THREAD_PRIO);

    while (1)
    {
	vTaskDelay(DHCP_FINE_TIMER_MSECS / portTICK_RATE_MS);
		if (server_netif.ip_addr.addr)
		{
			xil_printf("DHCP request success\r\n");
			print_ip_settings(&(server_netif.ip_addr), &(server_netif.netmask), &(server_netif.gw));
			sys_thread_new("listen", listen_thread, 0,
					THREAD_STACKSIZE,
					3);

			break;
		}
	}
    vTaskDelete(NULL);
    return 0;
}

// Connection Thread : Makes a Send or Recv thread based on user input.
void Connection_Thread(void *p)
{
	int sd = *(int *)p;
	char recv_buf[10];
	int n;
	static int Connection_Tries = 0;

	char* Welcome_Msg = "If you would like to Send data, type : Sender \r\n If you would like to Send data, type : Recv \r\n";

	size_t len = strlen(Welcome_Msg);
	send(sd,Welcome_Msg,len,0);

	while(Connection_Tries < 5)
	{
		if ((n = read(sd, recv_buf, 10)) < 0)
		{
			xil_printf("%s: error reading from socket %d, closing socket\r\n", __FUNCTION__, sd);
			break;
		}
		else
		{
			printf("Buffer = %s \r\n",recv_buf);

			if(strcmp(recv_buf,"Sender") == 0)
			{
				printf("Creating Sender Thread for %d\r\n",sd);

				sys_thread_new("Recv Thread", Recv_Thread,
								(void*)&sd,
								THREAD_STACKSIZE,
								DEFAULT_THREAD_PRIO);
				break;
			}
			else if(strcmp(recv_buf,"Recv") == 0)
			{
				printf("Creating Receiver Thread for %d\r\n",sd);

				sys_thread_new("Sender Thread", Send_Thread,
								(void*)&sd,
								THREAD_STACKSIZE,
								DEFAULT_THREAD_PRIO);
				break;
			}
			else
			{
				Connection_Tries++;
			}
		}
	}

	// Only close socket when client tried 5 times
	if(Connection_Tries >= 5)
	{
		close(sd);
	}

	vTaskDelete(NULL);
}

// Send Thread : The thread being generated for sending, this thread is created in the Connection Thread.
void Send_Thread(void *p)
{
	printf("Entered Sender Thread\r\n");
	int sd = *(int *)p;

	while(1)
	{
		if(Send_Data)
		{
			// Lock mutex and copy data to local buffer
			if(xSemaphoreTake(buffer_mutex, portMAX_DELAY) == pdTRUE)
			{
				memcpy(send_buf, Frame_Buffer, FRAME_BUFFER_SIZE_BYTES);
				xSemaphoreGive(buffer_mutex);
			}

			//printf("Sending Data to socket %d",sd);
			send(sd,send_buf,FRAME_BUFFER_SIZE_BYTES,0);
			Send_Data = false;
		}
	}

	close(sd);
	vTaskDelete(NULL);
}

// Recv Thread : The thread being generated for receiving, this thread is created in the Connection Thread.
void Recv_Thread(void *p)
{
	printf("Entered Receiver Thread\r\n");

	int sd = *(int *)p;
	int n;

	while (1)
	{
		// Receive complete frame - TCP may split it into multiple packets
		int total_received = 0;
		while(total_received < FRAME_BUFFER_SIZE_BYTES)
		{
			n = read(sd, recv_buf + total_received, FRAME_BUFFER_SIZE_BYTES - total_received);

			if (n < 0)
			{
				xil_printf("%s: error reading from socket %d\r\n", __FUNCTION__, sd);
			}
			else if (n == 0)
			{
				xil_printf("%s: connection closed by client\r\n", __FUNCTION__);
				close(sd);
				vTaskDelete(NULL);
			}

			total_received += n;
		}

		if(xSemaphoreTake(buffer_mutex, portMAX_DELAY) == pdTRUE)
		{
			memcpy(Frame_Buffer, recv_buf, FRAME_BUFFER_SIZE_BYTES);
			Send_Data = true;
			xSemaphoreGive(buffer_mutex);
		}
	}

	/* close connection */
	close(sd);
	vTaskDelete(NULL);
}

// Listen Thread : Listens on sockets, creates a connection thread for every client once a client connects.
void listen_thread(void *p)
{
	int sock;
	int size;

	// Create mutex for buffer protection
	buffer_mutex = xSemaphoreCreateMutex();
	if(buffer_mutex == NULL)
	{
		xil_printf("Failed to create mutex\r\n");
		return;
	}

	struct sockaddr_in address, remote;

	memset(&address, 0, sizeof(address));

	if ((sock = lwip_socket(AF_INET, SOCK_STREAM, 0)) < 0)
		return;

	address.sin_family = AF_INET;
	address.sin_port = htons(echo_port);
	address.sin_addr.s_addr = INADDR_ANY;


	if (lwip_bind(sock, (struct sockaddr *)&address, sizeof (address)) < 0)
		return;

	lwip_listen(sock, 0);

	size = sizeof(remote);

	while (1)
	{
		if ((new_sd[connection_index] = lwip_accept(sock, (struct sockaddr *)&remote, (socklen_t *)&size)) > 0)
		{
			sys_thread_new("Connection", Connection_Thread,
				(void*)&(new_sd[connection_index]),
				THREAD_STACKSIZE,
				4);
			if (++connection_index>= MAX_CONNECTIONS)
			{
				break;
			}
		}
	}
	xil_printf("Maximum number of connections reached, No further connections will be accepted\r\n");
	vTaskSuspend(NULL);
}
