#include <cstdint>

typedef struct {
  uint32_t u32Weight; /* coffee weight [mg] */
  uint32_t u32Time;   /* extraction time [ms] */
} STRUCT_RECIPE;

typedef enum {
  RECIPE_ERROR,
  RECIPE_OK,
  RECIPE_BUSY
} ENUM_RECIPE_STATUS;

/**
 * @brief Initialize recipe communiation
 */
void InitRecipe(void);

/**
 * @brief Send recipe to peer device
 * @param psRecipe Pointer to STRUCT_RECIPE containing the recipe to be sent
 * @return true if the recipe was sent successfully, false otherwise
 */
bool SendRecipe(STRUCT_RECIPE * psRecipe);

/**
 * @brief Check if recipe is available from peer device
 * @return true if recipe is available, false otherwise
 */
bool IsRecipeAvailable(void);

/**
 * @brief Receive recipe from peer device
 * @param psRecipe Pointer to STRUCT_RECIPE where the received recipe will be stored
 * @return true if recipe was received successfully, false otherwise
 */
bool ReceiveRecipe(STRUCT_RECIPE * psRecipe);

/**
 * @brief Cycle recipe communication state machine
 * @return ENUM_RECIPE_STATUS indicating the current status of the recipe communication
 */
ENUM_RECIPE_STATUS CycleRecipe(void);

/**
 * @brief Print the MAC address of the device
 */
void PrintMacAdress(void);