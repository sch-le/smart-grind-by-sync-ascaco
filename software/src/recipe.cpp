#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_now.h>
#include <Arduino.h>
#include <string.h>

#include "recipe.h"

#define COMM_TIMEOUT_MS 1000u   /* ACK-Timeout [ms] */
#define COMM_MAX_TX_RETRIES 5u  /* max. retries after timeout */

#define SERVICE_ID_RECIPE           0x00u
#define SERVICE_ID_RECIPE_FINISHED  0x01u
#define SERVICE_ID_ACK              0xFFu

typedef enum {
  RECIPE_COMM_IDLE = 0,
  RECIPE_COMM_SEND,
  RECIPE_COMM_ACK_WAIT,
  RECIPE_COMM_ERROR,
} ENUM_RECIPE_COMM_STATUS;

static const uint8_t peerAddress[6] = {0x10, 0x20, 0xBA, 0x46, 0x0B, 0x30};
static esp_now_peer_info_t peerInfo;

static ENUM_RECIPE_COMM_STATUS eCommStatus = RECIPE_COMM_IDLE;
static uint32_t u32TimeOld = 0u;

/* send-buffer */
static uint8_t abyTxBuffer[sizeof(STRUCT_RECIPE) + 1u]; /* +1 for service-id */
static uint8_t u8TxLen = 0u;
static uint8_t u8TxRetries = 0u;

/* receive-buffer */
static uint8_t abyRxBuffer[sizeof(STRUCT_RECIPE) + 1u];
static uint8_t u8RxLen = 0u;

/* send and receive callback functions */
static void OnDataSent(const esp_now_send_info_t *tx_info, esp_now_send_status_t status);
static void OnDataRecv(const esp_now_recv_info_t *rx_info, const uint8_t *data, int len);

void InitRecipe(void)
{
  WiFi.mode(WIFI_STA);
  WiFi.STA.begin();

  if (esp_now_init() != ESP_OK) { return; }

  esp_now_register_send_cb(OnDataSent);
  esp_now_register_recv_cb(OnDataRecv);

  memset(&peerInfo, 0u, sizeof(peerInfo));
  memcpy(peerInfo.peer_addr, peerAddress, sizeof(peerInfo.peer_addr));
  esp_now_add_peer(&peerInfo);

  // read MAC address for debugging purposes
  // #TODO: implement a function for auto-detecting the peer MAC address
  //        so that it doest not have to be hardcoded in the source code
  uint8_t baseMac[6];
  esp_err_t ret = esp_wifi_get_mac(WIFI_IF_STA, baseMac);
  if (ret == ESP_OK) {
    Serial.printf("  - MAC:%02x:%02x:%02x:%02x:%02x:%02x\n",
                  baseMac[0], baseMac[1], baseMac[2],
                  baseMac[3], baseMac[4], baseMac[5]);
  } else {
    Serial.println("  - Failed to read MAC address");
  }

  eCommStatus = RECIPE_COMM_IDLE;
  u8TxLen = 0u;
  u8TxRetries = 0u;
  u32TimeOld = 0u;
  u8RxLen = 0u;
}

bool SendRecipe(STRUCT_RECIPE * psRecipe, bool finished)
{
  if (psRecipe == nullptr) { return false; }

  /* copy data to tx buffer */
  if (finished) {
    abyTxBuffer[0u] = (uint8_t)SERVICE_ID_RECIPE_FINISHED;
  } else {
    abyTxBuffer[0u] = (uint8_t)SERVICE_ID_RECIPE;
  }
  memcpy(&abyTxBuffer[1u], psRecipe, sizeof(STRUCT_RECIPE));
  u8TxLen = sizeof(STRUCT_RECIPE) + 1u;
  
  /* set tx state */
  u8TxRetries = 0u;
  eCommStatus = RECIPE_COMM_SEND;
  return true;
}

bool IsRecipeAvailable(void)
{
  if (u8RxLen > 0u)
  {
    if ((abyRxBuffer[0u] == SERVICE_ID_RECIPE) || (abyRxBuffer[0u] == SERVICE_ID_RECIPE_FINISHED))
    { return true; }
  }
  return false;
}

bool ReceiveRecipe(STRUCT_RECIPE * psRecipe, bool * finished)
{
  if ((psRecipe == nullptr) || (finished == nullptr)) { return false; }

  if (!IsRecipeAvailable()) { return false; }
  memcpy(psRecipe, &abyRxBuffer[1u], sizeof(STRUCT_RECIPE));
  *finished = (abyRxBuffer[0u] == SERVICE_ID_RECIPE_FINISHED);

  /* send ACK back, #TODO: senden kann an dieser stelle im callback noch fehlschalgen, hier müsste eigentlich nochmal überprüft werden */
  uint8_t ack = SERVICE_ID_ACK;
  esp_now_send((uint8_t *)peerAddress, &ack, 1u);

  /* clear rx buffer */
  u8RxLen = 0u;
  return true;
}

ENUM_RECIPE_STATUS CycleRecipe(void)
{
  switch (eCommStatus)
  {
    case RECIPE_COMM_IDLE:
    {
      return RECIPE_OK;
    }

    case RECIPE_COMM_SEND:
    {
      esp_err_t eRes = esp_now_send((uint8_t *)peerAddress, abyTxBuffer, u8TxLen);
      if (eRes == ESP_OK)
      {
        u32TimeOld = millis();
        eCommStatus = RECIPE_COMM_ACK_WAIT;
        return RECIPE_BUSY;
      }
      else
      {
        eCommStatus = RECIPE_COMM_ERROR;
        return RECIPE_ERROR;
      }
    }

    case RECIPE_COMM_ACK_WAIT:
    {
      /* check for incoming ACK */
      if (u8RxLen > 0u)
      {
        if (abyRxBuffer[0u] == SERVICE_ID_ACK)
        {
          /* consume ACK */
          u8RxLen = 0u;
          eCommStatus = RECIPE_COMM_IDLE;
          u8TxRetries = 0u;
          u32TimeOld = 0u;
          return RECIPE_OK;
        }
        else
        {
          /* ignore other incoming packets while waiting */
          u8RxLen = 0u;
        }
      }

      /* timeout */
      if ((u32TimeOld != 0u) && ((millis() - u32TimeOld) > COMM_TIMEOUT_MS))
      {
        u8TxRetries++;
        if (u8TxRetries > COMM_MAX_TX_RETRIES)
        {
          eCommStatus = RECIPE_COMM_ERROR;
          return RECIPE_ERROR;
        }

        /* retry */
        eCommStatus = RECIPE_COMM_SEND;
        return RECIPE_BUSY;
      }

      return RECIPE_BUSY;
    }

    case RECIPE_COMM_ERROR:
    default:
    {
      /* clear state and buffers */
      u8TxLen = 0u;
      u8TxRetries = 0u;
      u32TimeOld = 0u;
      u8RxLen = 0u;
      eCommStatus = RECIPE_COMM_IDLE;
      return RECIPE_ERROR;
    }
  }

  return RECIPE_ERROR;
}

void PrintMacAdress(void)
{
  uint8_t baseMac[6];
  esp_err_t ret = esp_wifi_get_mac(WIFI_IF_STA, baseMac);
  if (ret == ESP_OK) {
    Serial.printf("MAC:%02x:%02x:%02x:%02x:%02x:%02x\n",
                  baseMac[0], baseMac[1], baseMac[2],
                  baseMac[3], baseMac[4], baseMac[5]);
  } else {
    Serial.println("Failed to read MAC address");
  }
}

static void OnDataSent(const esp_now_send_info_t *tx_info, esp_now_send_status_t status)
{
  (void)tx_info;

  if (status != ESP_NOW_SEND_SUCCESS)
  {
    /* mark error so CycleRecipe can handle retries */
    eCommStatus = RECIPE_COMM_ERROR;
  }
}

static void OnDataRecv(const esp_now_recv_info_t *rx_info, const uint8_t *data, int len)
{
  (void)rx_info;
  
  if ((len > 0) && (len <= (int)sizeof(abyRxBuffer))) {
    memcpy(abyRxBuffer, data, len);
    u8RxLen = len;
  }
}