/*!
 \file   devicetask.c
 \date   June-2025 (created)
 \brief  device task handler
*/
#include "taskhandler.h"
#include "main.h"

static uint8_t txBuffer[wMaxPacketSize];
static AppLayerPacket_t *response = (AppLayerPacket_t*)txBuffer;
static bool searchActive = false;

/*!
 \brief Sends an app-layer packet to the host
 \param Command code
 \param PDU size
*/
static void SendToHost(uint8_t opcode, uint16_t size)
{
	uint16_t packet_size;
	
	if (size > APP_PACKET_DATA_SIZE_MAX) {
		size = APP_PACKET_DATA_SIZE_MAX;
	}
	
	response->rep_id = eRepId_4;
	response->opcode = opcode;
	response->data_size = (uint8_t)size;
	packet_size = APP_PACKET_HEADER_SIZE + size;
	
	USB_SendToHost(txBuffer, packet_size);
}

/*!
 \brief Search ROM on a 1-Wire bus
 \param optional parameter
*/
void TaskSearchRom(void *prm)
{
	bool result;
	
	/* The first command of a new enumeration must restart the search state */
	if (!searchActive) {
		OW_ClearSearchResult();
		searchActive = true;
	}
	
	result = OW_SearchRom(response->data);
	
	if (!result) {
		memset(response->data, 0, OW_ROM_SIZE);
		OW_ClearSearchResult();
		searchActive = false;
	}
	
	SendToHost(eOwSearchRom, OW_ROM_SIZE);
}

/*!
 \brief Reset/Presence procedure on a 1-Wire bus
 \param optional parameter
*/
void TaskBusReset(void *prm)
{
	/* A bus reset also aborts any search in progress */
	searchActive = false;
	OW_ClearSearchResult();
	
	response->data[0] = OW_Reset() ? 0 : 1;
	SendToHost(eOwBusReset, 1);
}

/*!
 \brief Writes data on the 1-Wire bus
 \param optional parameter
*/
void TaskBusWrite(void *prm)
{
	UsbPacket_t *packet = (UsbPacket_t*)prm;
	AppLayerPacket_t *tx_buff = (AppLayerPacket_t*)packet->data;
	uint8_t count = tx_buff->data_size;
	
	if (packet->len < APP_PACKET_HEADER_SIZE ||
	    count > APP_PACKET_DATA_SIZE_MAX ||
	    (uint16_t)(APP_PACKET_HEADER_SIZE + count) > packet->len) {
		USB_ReleasePacket(packet);
		SendToHost(eOwBusWrite, 0);
		return;
	}
	
	for (uint8_t i = 0; i < count; i++) {
		OW_WriteByte(tx_buff->data[i]);
	}
	
	USB_ReleasePacket(packet);
	SendToHost(eOwBusWrite, 0);
}

/*!
 \brief Reads data from the 1-Wire bus
 \param optional parameter
*/
void TaskBusRead(void *prm)
{
	UsbPacket_t *packet = (UsbPacket_t*)prm;
	AppLayerPacket_t *rx_buff = (AppLayerPacket_t*)packet->data;
	uint16_t size;
	
	if (packet->len < APP_PACKET_HEADER_SIZE + sizeof(uint16_t) ||
	    rx_buff->data_size < sizeof(uint16_t) ||
	    rx_buff->data_size > APP_PACKET_DATA_SIZE_MAX ||
	    (uint16_t)(APP_PACKET_HEADER_SIZE + rx_buff->data_size) > packet->len) {
		USB_ReleasePacket(packet);
		SendToHost(eOwBusRead, 0);
		return;
	}
	
	memcpy(&size, rx_buff->data, sizeof(size));
	if (size > APP_PACKET_DATA_SIZE_MAX) {
		size = APP_PACKET_DATA_SIZE_MAX;
	}
	
	for (uint16_t i = 0; i < size; i++) {
		response->data[i] = OW_ReadByte();
	}
	
	USB_ReleasePacket(packet);
	SendToHost(eOwBusRead, size);
}
