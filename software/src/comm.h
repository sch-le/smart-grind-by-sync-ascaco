#include <cstdint>

typedef enum {
  SERVICE_ID_RECIPE = 0x00u,
  SERVICE_ID_RECIPE_FEEDBACK = 0x01u,
  SERVICE_ID_ACK = 0xFFu,
} ENUM_SERVICE_ID;

typedef struct {
  uint32_t u32Weight; /* coffee weight [mg] */
  uint32_t u32Time;   /* extraction time [ms] */
} STRUCT_RECIPE;


void InitComm(void);

bool SendData(ENUM_SERVICE_ID eServiceId, uint8_t * pu8Data, uint8_t u8DataLen);

bool IsDataAvailable(ENUM_SERVICE_ID * peServiceId, uint8_t * pu8DataLen);

bool ReceiveData(uint8_t * pu8Data, uint8_t u8DataLen);