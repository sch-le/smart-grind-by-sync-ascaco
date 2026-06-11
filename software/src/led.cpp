#include "Arduino.h"

/*****************************************************************************/
void InitLed (void)
{
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);
}

/*****************************************************************************/
void ToggleLed (void)
{
  digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
}