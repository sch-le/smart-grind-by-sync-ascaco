#include <Arduino.h>
#include <esp_now.h>
#include <WiFi.h>
#include <esp_wifi.h>

#include "comm.h"

#define COMM_BUFFER_SIZE 256u

uint8_t peerAddress[] = {0x10, 0x51, 0xDB, 0xD5, 0x4E, 0xFA};
esp_now_peer_info_t peerInfo;
byte abyRxData[COMM_BUFFER_SIZE];
byte abyTxData[COMM_BUFFER_SIZE];
uint8_t u8RxDataLen;
uint8_t u8TxDataLen;

static void OnDataSent(const esp_now_send_info_t *tx_info, esp_now_send_status_t status);
static void OnDataRecv(const esp_now_recv_info_t *rx_info, const uint8_t *data, int len);

void InitComm()
{
  /* set device as Wi-Fi station*/
  WiFi.mode(WIFI_STA);
  WiFi.STA.begin();

  /* initialize esp_now */
  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }

  /* register send callback*/
  esp_now_register_send_cb(OnDataSent);

  /* register receive callback */
  esp_now_register_recv_cb(OnDataRecv);

  /* register peer */
  memcpy(peerInfo.peer_addr, peerAddress, sizeof(peerInfo.peer_addr));

  /* add peer */
  if (esp_now_add_peer(&peerInfo) != ESP_OK) {
    Serial.println("Error adding peer");
    return;
  }
}

bool SendData(ENUM_SERVICE_ID eServiceId, uint8_t * pu8Data, uint8_t u8DataLen)
{
  if (u8DataLen > COMM_BUFFER_SIZE) { return false; }
  if ((u8DataLen != 0u) && (pu8Data == nullptr)) { return false; }

  abyTxData[0u] = (byte)eServiceId;
  if (u8DataLen != 0u) {
    memcpy(&abyTxData[1], pu8Data, u8DataLen);
  }
  u8TxDataLen = u8DataLen + 1u;

  esp_now_send(peerAddress, abyTxData, u8TxDataLen);

  return true;
}

bool IsDataAvailable(ENUM_SERVICE_ID * peServiceId, uint8_t * pu8DataLen)
{
  if (u8RxDataLen == 0u) { return false; }

  *peServiceId = (ENUM_SERVICE_ID)abyRxData[0];
  *pu8DataLen = u8RxDataLen - 1u;
  return true;
}

bool ReceiveData(uint8_t * pu8Data, uint8_t u8DataLen)
{
  if (u8RxDataLen == 0u) { return false; }

  if (pu8Data != nullptr) { memcpy(pu8Data, &abyRxData[1], u8DataLen); }  
  u8RxDataLen = 0u;
  return true;
}

static void OnDataSent(const esp_now_send_info_t *tx_info, esp_now_send_status_t status)
{
  Serial.print("Last Packet Send Status: ");
  Serial.println(status == ESP_NOW_SEND_SUCCESS ? "Delivery Success" : "Delivery Fail");
}

static void OnDataRecv(const esp_now_recv_info_t *rx_info, const uint8_t *data, int len)
{
  if ((len > 0) && (len <= COMM_BUFFER_SIZE)) {
    memcpy(abyRxData, data, len);
    u8RxDataLen = len;
  }

  Serial.printf("Package received from: %02X:%02X:%02X:%02X:%02X:%02X\n",
    rx_info->src_addr[0], rx_info->src_addr[1], rx_info->src_addr[2],
    rx_info->src_addr[3], rx_info->src_addr[4], rx_info->src_addr[5]);
  Serial.printf("  - Data: %02X:%02x:%02X...", data[0], data[1], data[2]);
  Serial.printf("  - Length: %d\n", len);
  Serial.println();
}