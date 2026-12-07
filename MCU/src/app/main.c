/*!
 \file   main.c
 \date   November-2024 (created)
 \brief  main application module
*/
#include "main.h"
#include "scheduler.h"
#include "systick.h"
#include "taskhandler.h"

static HidProp_t hidProp;
static HidEndp_t hidEndp;
static volatile bool isHeartbeatSend = false;
static uint8_t usbRxBuffer[wMaxPacketSize];

/* Copies of received reports. The scheduler only stores a pointer, so tasks
   must not keep a pointer to the ISR-owned USB receive buffer. */
static UsbPacket_t packetPool[TASK_QUEUE_SIZE];
static volatile bool packetInUse[TASK_QUEUE_SIZE];
static uint16_t nextPacket = 0;
static AppLayerPacket_t heartbeat = {
	eRepId_4, eUsbHeartbeat, 5, {1, 2, 3, 4, 5}
};

/*!
 \brief Program entry point
*/
int main(void)
{
    /* Initialize the USB hardware */
    Wait_ticks(3000000);
    Set_System();
    hidEndp.rx_buffer = usbRxBuffer;
    hidEndp.rx_handler = USB_HandleRxData;
    USB_SetHidEndp(&hidEndp);
    hidProp.rx_buffer = usbRxBuffer;
    hidProp.rx_handler = USB_HandleRxData;
    USB_SetHidProp(&hidProp);
    USB_Interrupts_Config();
    Set_USBClock();
    USB_Init();
    
    /* Program startup indicator */
    LED_Init(LED1_PORT, LED1_PIN);
    LED_Blink(LED1_PORT, LED1_PIN, 1000000);
    
    /* Initialize the task scheduler */
    InitTaskSheduler(&BackgroundTask);
    
    /* Initialize the 1-Wire Bus */
    OW_InitBus();
    
    /* Initializing the SysTick Timer */
    InitSystickTimer(SysTick_Callback);
    StartSystickTimer(300);
	
    /* Enable Watchdog */
#ifndef DEBUG
    InitWatchdog();
#endif
	
    __enable_irq();
    
    /* Mailoop */
    while (1)
	{
        RunTaskSheduler();
	}
}

/*!
 \brief Background task
*/
void BackgroundTask(void)
{
    /* Reload watchdog */
#ifndef DEBUG
    WatchdogReload(KR_KEY_Reload);
#endif
    
    /* Send USB Heartbeat */
    if (isHeartbeatSend) {
        isHeartbeatSend = false;
        USB_SendToHost((uint8_t*)&heartbeat,
                       APP_PACKET_HEADER_SIZE + heartbeat.data_size);
    }
}

/*!
 \brief USB receive callback function
*/
void USB_HandleRxData(void)
{
    uint16_t len = USB_GetRxDataLength();
    AppLayerPacket_t *request;
    UsbPacket_t *packet = NULL;
    uint16_t i;
    uint32_t primask;

    /* Ignore runt packets and malformed application-layer packets */
    if (len < APP_PACKET_HEADER_SIZE) {
        return;
    }

    request = (AppLayerPacket_t*)usbRxBuffer;
    if (request->rep_id != eRepId_3) {
        return;
    }
    if (request->data_size > APP_PACKET_DATA_SIZE_MAX ||
        (uint16_t)(APP_PACKET_HEADER_SIZE + request->data_size) > len) {
        return;
    }

    switch (request->opcode) {
        case eOwSearchRom:
            PutTask(TaskSearchRom, NULL);
            return;
        case eOwBusReset:
            PutTask(TaskBusReset, NULL);
            return;
        case eOwBusWrite:
        case eOwBusRead:
            break;
        default:
            return;
    }

    /* Take a snapshot of the report before the USB peripheral can reuse it */
    primask = __get_PRIMASK();
    __disable_irq();
    for (i = 0; i < TASK_QUEUE_SIZE; i++) {
        uint16_t candidate = (uint16_t)((nextPacket + i) % TASK_QUEUE_SIZE);
        if (!packetInUse[candidate]) {
            nextPacket = (uint16_t)((candidate + 1) % TASK_QUEUE_SIZE);
            packetInUse[candidate] = true;
            packet = &packetPool[candidate];
            packet->len = len;
            memcpy(packet->data, usbRxBuffer, len);
            break;
        }
    }
    if (!primask) {
        __enable_irq();
    }

    /* Drop the command if every packet copy is still in use */
    if (packet == NULL) {
        return;
    }

    request = (AppLayerPacket_t*)packet->data;
    if (request->opcode == eOwBusWrite) {
        PutTask(TaskBusWrite, packet);
    }
    else {
        PutTask(TaskBusRead, packet);
    }
}

void USB_ReleasePacket(void *packet)
{
    uint16_t i;
    uint32_t primask = __get_PRIMASK();

    __disable_irq();
    for (i = 0; i < TASK_QUEUE_SIZE; i++) {
        if (packet == &packetPool[i]) {
            packetInUse[i] = false;
            break;
        }
    }
    if (!primask) {
        __enable_irq();
    }
}

/*!
 \brief SysTick event callback function
*/
void SysTick_Callback(void)
{
    isHeartbeatSend = true;
}
